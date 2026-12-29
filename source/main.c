static void progress(void);
#define REPORT_PROGRESS progress
#include "btstack_event.h"
#include "btstack_memory.h"
#include "btstack_run_loop_posix.h"
#include "classic/btstack_link_key_db_memory.h"
#include "classic/rfcomm.h"
#include "classic/sdp_server.h"
#include "classic/sdp_util.h"
#include "hci.h"
#include "l2cap.h"
#include "obex.h"
#include <errno.h>
#include <signal.h>
static int fd = -1, waiting, approved, finish, ready;
static bd_addr_t peer;
static uint16_t cid;
static time_t start, active;
static btstack_data_source_t source;
static btstack_timer_source_t timer;
static btstack_packet_callback_registration_t events;
static void (*receive)(uint8_t, uint8_t *, uint16_t);
static void reg(void (*f)(uint8_t, uint8_t *, uint16_t)) { receive = f; }
static void state(const char *msg) {
  if (strncmp(msg, "PROGRESS ", 9))
    puts(!strncmp(msg, "PAIR ", 5)   ? "PAIR"
         : !strncmp(msg, "/mnt/", 5) ? "Saved"
                                     : msg);
  FILE *f = fopen("state.new", "w");
  if (f) {
    fprintf(f, "%s", msg);
    fclose(f);
    rename("state.new", "state");
  }
}
static void progress(void) {
  static time_t last;
  time_t now = time(NULL);
  if (last == now && (!length_known || count != total))
    return;
  last = now;
  char line[640];
  snprintf(line, sizeof line, "PROGRESS %llu %llu %s", count, total,
           strrchr(target, '/') + 1);
  state(line);
}
static void fail(const char *why) {
  state(why);
  exit(1);
}
static void input(btstack_data_source_t *s,
                  btstack_data_source_callback_type_t type) {
  static _Alignas(4) uint8_t raw[HCI_INCOMING_PACKET_BUFFER_SIZE + 32];
  static unsigned have;
  uint8_t buf[8192], *p = raw + 15;
  int n = read(fd, buf, sizeof buf);
  if (n < 0 && errno != EAGAIN && errno != EINTR)
    fail("Controller read failed");
  for (int i = 0; i < n; i++) {
    p[have++] = buf[i];
    unsigned head = p[0] == 4 ? 3 : p[0] == 2 ? 5 : p[0] == 3 ? 4 : 0;
    if (!head)
      fail("Unexpected H4 packet");
    if (have < head)
      continue;
    unsigned amount =
        head + (head == 5 ? little_endian_read_16(p, 3) : p[head - 1]);
    if (amount > sizeof(raw) - 16)
      fail("Oversized H4 packet");
    if (have == amount) {
      have = 0;
      if (head != 4)
        receive(p[0], p + 1, amount - 1);
    }
  }
}
static int open_dev(void) {
  fd = open("/dev/stpbt", O_RDWR | O_NONBLOCK);
  if (fd < 0)
    fail("Cannot open stpbt");
  btstack_run_loop_set_data_source_fd(&source, fd);
  btstack_run_loop_set_data_source_handler(&source, input);
  btstack_run_loop_enable_data_source_callbacks(&source,
                                                DATA_SOURCE_CALLBACK_READ);
  btstack_run_loop_add_data_source(&source);
  return 0;
}
static void init(const void *cfg) {}
static int halt(void) { return close(fd); }
static int send_h4(uint8_t kind, uint8_t *data, int n) {
  uint8_t frame[4096];
  if (n < 0 || n >= sizeof frame)
    fail("H4 length");
  frame[0] = kind;
  memcpy(frame + 1, data, n);
  if (write(fd, frame, n + 1) != n + 1)
    fail("Controller write failed");
  return 0;
}
static const hci_transport_t transport = {.name = "STP",
                                          .init = init,
                                          .open = open_dev,
                                          .close = halt,
                                          .register_packet_handler = reg,
                                          .send_packet = send_h4};
static void opp(void) {
  static uint8_t record[256];
  uint8_t *a, *b;
#define NUM(x) de_add_number(record, DE_UINT, DE_SIZE_16, x)
#define UUID(q, x) de_add_number(q, DE_UUID, DE_SIZE_16, x)
  de_create_sequence(record);
  NUM(0);
  de_add_number(record, DE_UINT, DE_SIZE_32,
                sdp_create_service_record_handle());
  NUM(1);
  a = de_push_sequence(record);
  UUID(a, 0x1105);
  de_pop_sequence(record, a);
  NUM(4);
  a = de_push_sequence(record);
  b = de_push_sequence(a);
  UUID(b, 0x100);
  de_pop_sequence(a, b);
  b = de_push_sequence(a);
  UUID(b, 3);
  de_add_number(b, DE_UINT, DE_SIZE_8, 9);
  de_pop_sequence(a, b);
  b = de_push_sequence(a);
  UUID(b, 8);
  de_pop_sequence(a, b);
  de_pop_sequence(record, a);
  NUM(5);
  a = de_push_sequence(record);
  UUID(a, 0x1002);
  de_pop_sequence(record, a);
  NUM(9);
  a = de_push_sequence(record);
  b = de_push_sequence(a);
  UUID(b, 0x1105);
  de_add_number(b, DE_UINT, DE_SIZE_16, 0x100);
  de_pop_sequence(a, b);
  de_pop_sequence(record, a);
  NUM(0x100);
  de_add_data(record, DE_STRING, 6, (uint8_t *)"BookBT");
  NUM(0x303);
  a = de_push_sequence(record);
  de_add_number(a, DE_UINT, DE_SIZE_8, 255);
  de_pop_sequence(record, a);
  if (sdp_register_service(record))
    fail("SDP failed");
}
static uint8_t reply[7] = {0, 0, 3, 0x10, 0, 0x40, 0};
static unsigned pending;
static void on_packet(uint8_t type, uint16_t ch, uint8_t *p, uint16_t len) {
  static uint8_t buf[16384];
  static unsigned used;
  bd_addr_t address;
  if (type == RFCOMM_DATA_PACKET && ch == cid && done && len >= 3 &&
      p[0] == 0x81) {
    reply[0] = 0xa0;
    pending = reply[2] = 3;
    rfcomm_request_can_send_now_event(cid);
    return;
  }
  if (type == RFCOMM_DATA_PACKET && ch == cid && approved && !finish) {
    active = time(NULL);
    if (pending || len > sizeof buf - used)
      fail("OBEX packet overflow");
    memcpy(buf + used, p, len);
    used += len;
    if (used < 3 || used < be(buf + 1))
      return;
    reply[0] = request(buf, used);
    if (done)
      state(target);
    if (reply[0] >= 192)
      printf("OBEX op=%02x result=%02x bytes=%llu expected=%llu\n", buf[0],
             reply[0], count, total);
    pending = reply[2] = (buf[0] == 0x80 && reply[0] == 0xa0) ? 7 : 3;
    used = 0;
    rfcomm_request_can_send_now_event(cid);
    return;
  }
  if (type != HCI_EVENT_PACKET)
    return;
  switch (p[0]) {
  case BTSTACK_EVENT_STATE:
    if (btstack_event_state_get_state(p) == HCI_STATE_WORKING) {
      ready = 1;
      state("READY");
    }
    break;
  case HCI_EVENT_PIN_CODE_REQUEST:
    hci_event_pin_code_request_get_bd_addr(p, address);
    gap_pin_code_negative(address);
    break;
  case HCI_EVENT_USER_CONFIRMATION_REQUEST: {
    hci_event_user_confirmation_request_get_bd_addr(p, address);
    if (waiting || approved || finish) {
      gap_ssp_confirmation_negative(address);
      break;
    }
    memcpy(peer, address, 6);
    waiting = 1;
    char code[40];
    snprintf(code, sizeof code, "PAIR %06u",
             hci_event_user_confirmation_request_get_numeric_value(p));
    state(code);
    break;
  }
  case RFCOMM_EVENT_INCOMING_CONNECTION: {
    uint16_t c = rfcomm_event_incoming_connection_get_rfcomm_cid(p);
    rfcomm_event_incoming_connection_get_bd_addr(p, address);
    if (!approved || memcmp(peer, address, 6) || cid) {
      rfcomm_decline_connection(c);
      break;
    }
    cid = c;
    rfcomm_accept_connection(c);
    break;
  }
  case RFCOMM_EVENT_CHANNEL_OPENED:
    if (rfcomm_event_channel_opened_get_status(p))
      fail("Channel failed");
    state("RECEIVING");
    active = time(NULL);
    break;
  case RFCOMM_EVENT_CAN_SEND_NOW:
    if (pending) {
      unsigned n = pending;
      pending = 0;
      if (rfcomm_send(cid, reply, n) && !done)
        fail("Reply failed");
      if (done) {
        state(target);
        finish = 6;
      } else if (reply[0] >= 0xc0) {
        state(reason ? reason : "Ошибка приёма");
        finish = 5;
      }
    }
    break;
  case RFCOMM_EVENT_CHANNEL_CLOSED:
    if (!done && !finish)
      fail("Connection closed");
    exit(done ? 0 : 1);
  }
}
static void tick(btstack_timer_source_t *t) {
  if (finish && !--finish)
    exit(done ? 0 : 1);
  if (!finish && !done && !access("stop", F_OK)) {
    if (waiting) {
      waiting = 0;
      gap_ssp_confirmation_negative(peer);
      state("Stopped");
      finish = 2;
    } else {
      fail("Stopped");
    }
  }
  if (waiting && !access("yes", F_OK)) {
    waiting = 0;
    approved = 1;
    gap_ssp_confirmation_response(peer);
    state("PAIRED");
  }
  if (!ready && time(NULL) - start > 25)
    fail("Bluetooth controller did not respond");
  if (!finish && (time(NULL) - active > 150))
    fail("Timeout");
  btstack_run_loop_set_timer(t, 250);
  btstack_run_loop_add_timer(t);
}
int main(void) {
  setbuf(stdout, NULL);
  start = active = time(NULL);
  atexit(cleanup);

  puts("BookBT 2.0.1");
  state("STARTING");
  btstack_memory_init();
  btstack_run_loop_init(btstack_run_loop_posix_get_instance());
  hci_init(&transport, NULL);
  hci_set_link_key_db(btstack_link_key_db_memory_instance());
  events.callback = on_packet;
  hci_add_event_handler(&events);
  gap_set_security_level(LEVEL_3);
  gap_ssp_set_io_capability(SSP_IO_CAPABILITY_DISPLAY_YES_NO);
  gap_ssp_set_auto_accept(0);
  gap_set_local_name("BookBT Kindle");
  gap_set_class_of_device(0x10010c);
  l2cap_init();
  rfcomm_init();
  rfcomm_register_service(on_packet, 9, 0xffff);
  sdp_init();
  opp();
  gap_discoverable_control(1);
  gap_connectable_control(1);
  btstack_run_loop_set_timer_handler(&timer, tick);
  tick(&timer);
  hci_power_control(HCI_POWER_ON);
  btstack_run_loop_execute();
  return 0;
}
