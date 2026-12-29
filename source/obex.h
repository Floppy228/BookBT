#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#ifndef BOOKBT_FOLDER
#define BOOKBT_FOLDER "/mnt/us/documents/"
#endif
#ifndef REPORT_PROGRESS
#define REPORT_PROGRESS() ((void)0)
#endif
#ifdef __linux__
#include <sys/syscall.h>
#endif
static FILE *out;
static unsigned long long total, count;
static int length_known;
static int connected, named, done;
static char target[512], partial[512], detail[768];
static int owns_partial;
static uint16_t be(const unsigned char *p) { return (p[0] << 8) | p[1]; }
static void cleanup(void) {
  if (out) {
    fclose(out);
    out = NULL;
  }
  if (owns_partial)
    remove(partial);
}
#include "miniz.h"
static const char *reason;
static int archive_ok(void) {
  mz_zip_archive z = {0};
  int ok = 0;
  reason = "Не удалось прочитать принятый файл";
  if (fflush(out) || fseek(out, 0, SEEK_SET))
    return 0;
  reason = "Не удалось открыть ZIP внутри EPUB";
  if (!mz_zip_reader_init_cfile(&z, out, count, 0))
    return 0;
  int container = mz_zip_reader_locate_file(&z, "META-INF/container.xml", NULL,
                                            MZ_ZIP_FLAG_CASE_SENSITIVE);
  int mime = mz_zip_reader_locate_file(&z, "mimetype", NULL,
                                       MZ_ZIP_FLAG_CASE_SENSITIVE);
  reason = "В EPUB отсутствует META-INF/container.xml";
  if (container < 0)
    goto end;
  mz_zip_archive_file_stat st;

  int package = 0;
  for (unsigned i = 0; i < z.m_total_files; i++) {
    reason = "Ошибка каталога ZIP";
    if (!mz_zip_reader_file_stat(&z, i, &st))
      goto end;

    size_t len = strlen(st.m_filename);
    if (len > 4 && !strcasecmp(st.m_filename + len - 4, ".opf"))
      package = 1;
  }
  if (mime >= 0) {
    char buf[64] = {0};
    reason = "Некорректный mimetype внутри EPUB";
    if (!mz_zip_reader_file_stat(&z, mime, &st) ||
        st.m_uncomp_size > sizeof buf ||
        !mz_zip_reader_extract_to_mem(&z, mime, buf, sizeof buf, 0) ||
        st.m_uncomp_size < 20 || memcmp(buf, "application/epub+zip", 20))
      goto end;
  } else if (!package) {
    reason = "В архиве нет mimetype и файла OPF";
    goto end;
  }
  reason = "Ошибка проверки данных ZIP или CRC";
  if (!mz_zip_validate_archive(&z, 0))
    goto end;
  ok = 1;
end:
  if (!ok)
    fprintf(stderr, "ZIP: %s\n",
            mz_zip_get_error_string(mz_zip_get_last_error(&z)));
  mz_zip_reader_end(&z);
  return ok;
}
static char suffix[40];
// OBEX names are UTF-16BE. Never use a sender-supplied path.
static char filename[1024];
static int decode_name(const unsigned char *b, unsigned len) {
  unsigned n = 0;
  for (unsigned i = 0; i < len; i += 2) {
    unsigned c = be(b + i);
    if (c >= 0xd800 && c <= 0xdbff) {
      if (i + 3 >= len)
        return 0;
      unsigned low = be(b + i + 2);
      if (low < 0xdc00 || low > 0xdfff)
        return 0;
      c = 0x10000 + ((c - 0xd800) << 10) + (low - 0xdc00);
      i += 2;
    }
    if ((c >= 0xdc00 && c <= 0xdfff) || !c || c == '/' || c == '\\' ||
        n + 4 >= sizeof filename)
      return 0;
    if (c < 32 || c == 127 || (c < 128 && strchr("<>:\"|?*", c)) ||
        (c >= 0x202a && c <= 0x202e) || (c >= 0x2066 && c <= 0x2069))
      c = '_';
    if (c < 128)
      filename[n++] = c;
    else {
      if (c < 2048)
        filename[n++] = 0xc0 | (c >> 6);
      else {
        if (c < 65536)
          filename[n++] = 0xe0 | (c >> 12);
        else {
          filename[n++] = 0xf0 | (c >> 18);
          filename[n++] = 0x80 | ((c >> 12) & 63);
        }
        filename[n++] = 0x80 | ((c >> 6) & 63);
      }
      filename[n++] = 0x80 | (c & 63);
    }
  }
  if (!n)
    return 0;
  filename[n] = 0;
  if (filename[0] == '.')
    filename[0] = '_';
  return 1;
}
// Keep compound suffixes and the original case. Truncate only on codepoint
// boundaries.
static int select_target(void) {
  size_t len = strlen(filename), extlen = 1 + strlen(suffix);
  const char *ext = filename + len - extlen;
  for (unsigned k = 0; k < 10000; k++) {
    char number[16] = "";
    if (k)
      snprintf(number, sizeof number, " (%u)", k);
    size_t max = 255 - extlen - strlen(number), stem = len - extlen;
    if (stem > max) {
      stem = max;
      while (stem && ((unsigned char)filename[stem] & 192) == 128)
        stem--;
    }
    snprintf(target, sizeof target, "%s%.*s%s%s", BOOKBT_FOLDER, (int)stem,
             filename, number, ext);
    struct stat st;
#ifdef _WIN32
    if (stat(target, &st) != 0)
#else
    if (lstat(target, &st) != 0)
#endif
      return errno == ENOENT;
  }
  errno = EEXIST;
  return 0;
}
static int choose_extension(const unsigned char *b, unsigned len) {
  if (len < 6 || (len & 1))
    return 0;
  if (!b[len - 2] && !b[len - 1])
    len -= 2;
  for (unsigned i = 0; i < len; i += 2)
    if (!b[i] && (b[i + 1] == 0 || b[i + 1] == '/' || b[i + 1] == '\\'))
      return 0;
  FILE *list = fopen("formats.txt", "r");
  if (!list) {
    reason = "Нет списка форматов. Перезапусти KOReader";
    return 0;
  }
  char line[64];
  size_t best = 0;
  while (fgets(line, sizeof line, list)) {
    size_t n = strcspn(line, "\r\n");
    line[n] = 0;
    if (n <= best || n >= sizeof suffix || 2 * (n + 1) >= len ||
        strspn(line, "abcdefghijklmnopqrstuvwxyz0123456789.+_-") != n ||
        line[0] == '.' || line[n - 1] == '.' || strstr(line, ".."))
      continue;
    unsigned base = len - 2 * (n + 1);
    if (b[base] || b[base + 1] != '.')
      continue;
    size_t j = 0;
    for (; j < n; j++) {
      unsigned k = base + 2 + 2 * j;
      unsigned c = b[k + 1];
      if (c >= 'A' && c <= 'Z')
        c += 32;
      if (b[k] || c != (unsigned char)line[j])
        break;
    }
    if (j == n) {
      memcpy(suffix, line, n + 1);
      best = n;
    }
  }
  fclose(list);
  if (!best)
    return 0;
  reason = "Некорректное имя файла";
  if (!decode_name(b, len))
    return 0;
  reason = "Не удалось выбрать имя файла в documents";
  return select_target();
}
static int io_failure(const char *where, int code) {
  fprintf(stderr, "BookBT: %s errno=%d (%s) bytes=%llu\n", where, code,
          strerror(code), count);
  snprintf(detail, sizeof detail, "%s (код %d)%s", where, code,
           code == ENOSPC   ? ". Недостаточно места"
           : code == EACCES ? ". Нет доступа"
           : code == EROFS  ? ". Только чтение"
                            : "");
  reason = detail;
  return 0xd0;
}
static int start_file(void) {
  snprintf(partial, sizeof partial, "%s.bookbt-%ld-%d.part", BOOKBT_FOLDER,
           (long)time(NULL), getpid());
  out = fopen(partial, "w+bx");
  if (!out)
    return io_failure("Не удалось создать временный файл", errno);
  owns_partial = 1;
  return 0;
}
static int publish(void) {
  if (fflush(out))
    return io_failure("Сбой записи на диск", errno);
  int bad = fclose(out);
  out = NULL;
  if (bad)
    return io_failure("Не удалось закрыть файл", errno);
  struct stat st;
  if (stat(partial, &st))
    return io_failure("Проверка временного файла", errno);
  if (st.st_size < 0 || (unsigned long long)st.st_size != count)
    return io_failure("Размер на диске не совпал", EIO);
  if (!select_target())
    return io_failure("Имя файла", errno);
// Never replace an existing document, even if it appeared during transfer.
#if defined(__linux__) && defined(SYS_renameat2)
  if (!syscall(SYS_renameat2, AT_FDCWD, partial, AT_FDCWD, target, 1)) {
    owns_partial = 0;
    return 0;
  }
#endif
  int err = 0;
// Older kernels: reserve the destination exclusively, then replace our empty
// file.
#ifndef _WIN32
  int reserve = open(target, O_EXCL | O_WRONLY | O_CREAT, 0600);
  if (reserve < 0)
    return io_failure("Создание файла", errno);
  close(reserve);
  if (!rename(partial, target)) {
    owns_partial = 0;
    return 0;
  }
  remove(target);
#endif
  FILE *in = fopen(partial, "rb");
  if (!in)
    return io_failure("Чтение временного файла", errno);
  FILE *dest = fopen(target, "wbx");
  if (!dest) {
    err = errno;
    fclose(in);
    return io_failure("Создание файла", err);
  }
  unsigned long long left = count;
  unsigned char block[16384];
  err = 0;
  while (left) {
    size_t need = left > sizeof block ? sizeof block : left;
    if (fread(block, 1, need, in) != need ||
        fwrite(block, 1, need, dest) != need) {
      err = errno ? errno : EIO;
      break;
    }
    left -= need;
  }
  fclose(in);
  if (fclose(dest) && !err)
    err = errno ? errno : EIO;
  if (err) {
    remove(target);
    return io_failure("Копирование в библиотеку", err);
  }
  return 0;
}
static int request(unsigned char *p, unsigned n) {
  reason = "Ошибка пакета OBEX";
  if (n < 3 || n != be(p + 1) || done)
    return 0xc0;
  if (p[0] == 0x80 && !connected && n >= 7) {
    connected = 1;
    return 0xa0;
  }
  if (!connected || (p[0] != 2 && p[0] != 0x82))
    return 0xc0;
  for (unsigned i = 3; i < n;) {
    unsigned id = p[i], kind = id >> 6;
    if (kind < 2 && n - i < 3)
      return 0xc0;
    unsigned size = kind == 3 ? 5 : kind == 2 ? 2 : be(p + i + 1);
    if (size > n - i || (kind < 2 && size < 3))
      return 0xc0;
    unsigned char *b = kind < 2 ? p + i + 3 : NULL;
    if (id == 1) {
      if (named)
        return 0xc0;
      reason = "Расширение файла не зарегистрировано в KOReader";
      if (!choose_extension(b, size - 3))
        return 0xcf;
      named = 1;
      reason = "Ошибка пакета OBEX";
    }
    if (id == 0xc3) {
      if (length_known)
        return 0xc0;
      total = ((unsigned)be(p + i + 1) << 16) | be(p + i + 3);
      length_known = 1;
      if (total < count)
        return 0xc0;
    }
    if (id == 0x48 || id == 0x49) {
      if (!named || (length_known && size - 3 > total - count))
        return 0xc0;
      if (!out && start_file())
        return 0xd0;
      if (size > 3 && fwrite(b, 1, size - 3, out) != size - 3)
        return io_failure("Запись данных", errno);
      count += size - 3;
      REPORT_PROGRESS();
    }
    i += size;
  }
  if (p[0] == 2)
    return 0x90;
  if (!out || (length_known && count != total)) {
    reason = "Файл получен не полностью";
    return 0xc0;
  }
  if ((!strcmp(suffix, "epub") || !strcmp(suffix, "epub3")) && !archive_ok())
    return 0xc0;
  if (publish()) {
    if (owns_partial && !out && access(partial, F_OK) == 0 &&
        access(target, F_OK) != 0) {
      owns_partial = 0;
      fprintf(stderr, "File retained at %s\n", partial);
      snprintf(detail, sizeof detail,
               "Не удалось завершить сохранение. Проверь файл %s", partial);
      reason = detail;
    }
    return 0xd0;
  }
  done = 1;
  return 0xa0;
}
