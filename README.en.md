# BookBT for KOReader

Send books from Android to Kindle over Bluetooth using the standard Android share menu. No Wi-Fi, cloud account or companion app required.

**[Download BookBT.zip](https://github.com/Floppy228/BookBT/releases/download/v2.0.1/BookBT.zip)** · [Русская инструкция](README.md) · [Report an issue](https://github.com/Floppy228/BookBT/issues)

## Compatibility

Book transfers have been tested on **Kindle Paperwhite 6 (12th generation)** with firmware 5.20.1 and KOReader v2026.07.1. Other models are unverified. The plugin interface is in Russian.

## Installation

1. Download **BookBT.zip** above. It includes the executable. GitHub’s “Source code” archives are for developers.
2. Exit KOReader and connect your Kindle to a computer via USB.
3. Extract the archive and copy the entire `bookbt.koplugin` folder into `koreader/plugins/`. To update, replace the files in the existing folder.
4. Safely eject the Kindle, turn on Bluetooth and launch KOReader.

Check that `koreader/plugins/bookbt.koplugin/main.lua` exists.

## Send a book

1. **On Kindle**, open KOReader’s top menu and tap the tools icon. Select **BookBT · Приём файлов → Начать** (Start).
2. **On Android**, select one book and tap **Share → Bluetooth → BookBT Kindle**.
3. Compare the pairing codes. Only if you initiated the transfer and the codes match, tap **Совпадает** (Match) and confirm on your phone.
4. Wait for **Файл сохранён** (File saved). Open `documents` in KOReader. Start another session for the next book.

The Kindle shows the file name and bytes received. A percentage bar appears when the sender supplies the file size. Tap **Отменить приём** to cancel.

> Other Bluetooth devices are temporarily unavailable during a session. Leave Bluetooth on and USB disconnected until the session ends.

## File support

BookBT accepts extensions registered by your KOReader installation, including EPUB, FB2, PDF and DJVU. Files are saved without conversion. If `Book.epub` already exists, the new copy becomes `Book (1).epub`.

## Troubleshooting

| Problem | Solution |
| --- | --- |
| Missing menu entry | Check the path to `main.lua` and look for the file `bookbt` beside it. Restart KOReader. |
| Kindle missing from device list | Forget **BookBT Kindle** on Android, start a new session and scan again. |
| Hidden or mismatched code | Tap **Отклонить** (Reject). Wait for the session to end before retrying. |
| Interrupted transfer | Check free space and resend. Sessions end after 150 seconds without incoming data. |
| Missing book | Refresh `documents` and check the path in the save confirmation. |
| Bluetooth unavailable after transfer | Restart the Kindle. |

Include your Kindle model, firmware, KOReader version and error message when reporting issues. Remove personal data from `koreader/plugins/bookbt.koplugin/bookbt.log` before sharing it.

To uninstall, exit KOReader and delete `koreader/plugins/bookbt.koplugin`. Received books remain in `documents`.

## License

Original BookBT code uses the [MIT license](LICENSE). The supplied executable includes [BTstack](bookbt.koplugin/BTstack-LICENSE.txt) and is for personal, non-commercial use only. [miniz](bookbt.koplugin/miniz-LICENSE.txt) retains its own terms.

BookBT is independent and is not affiliated with or endorsed by Amazon. Kindle is referenced solely for compatibility.

[Build instructions and hardware requirements](BUILD.md)
