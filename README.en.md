# BookBT for KOReader

[Download BookBT.zip](https://github.com/Floppy228/BookBT/releases/download/v2.0.1/BookBT.zip) · [Русская инструкция](README.md)

Receive a single document from Android over Bluetooth Object Push. No cloud account, Wi-Fi or companion app is required. The plugin UI is in Russian.

## Before you install

File transfer was tested on a Kindle Paperwhite 6 (12th generation) running firmware 5.20.1 and KOReader v2026.07.1. The 2.0.1 Bluetooth recovery changes were tested with simulations. Other devices are unverified. Requires an existing KOReader installation with access to the MediaTek controller at `/dev/stpbt` and the Kindle services `acsbtfd` and `btmanagerd`. ZenOS is optional.

BookBT pauses the system Bluetooth services during a session. Disconnect Bluetooth audio devices first. Back up important files. Do not connect USB until the session ends. If normal Bluetooth does not return, restart the Kindle.

## Install and receive a book

1. Download **BookBT.zip** from Releases. GitHub's automatic source archives do not include the ARM executable.
2. Exit KOReader. Connect via USB and extract the folder into `koreader/plugins/`. Check for `koreader/plugins/bookbt.koplugin/main.lua`. To upgrade, replace the files in the same folder.
3. Disconnect USB, switch on Bluetooth and wait for the switch to settle. Launch KOReader and choose **Tools → BookBT · Приём файлов → Начать**.
4. On Android, select a book and choose **Share → Bluetooth → BookBT Kindle**. Compare both six-digit codes. Tap **Совпадает** only if they match and you initiated the transfer. **Отклонить** rejects the request.
5. The panel shows progress and the file name. **Отменить приём** cancels the transfer. Wait for **Файл сохранён**, then open the **documents** folder. Refresh the file list if necessary.

The receiver checks extensions registered by KOReader. Duplicate names get a number. The session ends after 150 seconds without data. Storage, filesystem and sender limits still apply. The 32-bit OBEX Length header can describe up to 4,294,967,295 bytes. Larger transfers have not been tested.

## Troubleshooting

If the phone remembers an old pairing, forget BookBT Kindle and try again. Never toggle Bluetooth during a transfer. If ZenOS displays a power warning over a code, reject the request and retry after the session ends. If reporting an issue, review `bookbt.log` in the plugin directory for personal data before sharing it. To uninstall, exit KOReader and remove the plugin folder. Books in documents remain.

## Licensing

BookBT is independent and is not affiliated with or endorsed by Amazon. Kindle is referenced solely for compatibility. No Amazon firmware, jailbreak installer or DRM removal tool is included. Only transfer files you have permission to share.

Original BookBT code is covered by the [MIT license](LICENSE). The supplied executable includes [BTstack](bookbt.koplugin/BTstack-LICENSE.txt) and is for personal, non-commercial use only. [miniz](bookbt.koplugin/miniz-LICENSE.txt) retains its own terms. See the [build instructions](README.md#сборка) for source builds.
