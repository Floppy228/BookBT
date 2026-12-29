# Сборка BookBT из исходников

Приёмник для ARMv7 требует доступа к контроллеру MediaTek через `/dev/stpbt` и службам `acsbtfd` и `btmanagerd`.

Для сборки нужны Git, Python 3 и Zig 0.13.0 в PATH. Для тестов установите GCC и LuaJIT. Выполните в корне проекта в Bash.

```bash
git clone https://github.com/bluekitchen/btstack.git btstack
git -C btstack checkout "$(cat source/BTstack-version.txt)"
python3 source/build.py
python3 tests/receiver.py
luajit tests/ui.lua
python3 package.py
```

Переменные окружения ZIG и BTSTACK задают пути к исполняемому файлу Zig и каталогу BTstack. Тест приёмника использует GCC и временную папку. Для Windows нужен также windres. Тест интерфейса имитирует события KOReader и не проверяет физический экран или радиоканал.

## Компоненты и условия использования

- [BTstack](https://github.com/bluekitchen/btstack) используется для Bluetooth Classic, SDP и RFCOMM. Поставляемая сборка использует [условия BTstack для личного некоммерческого использования](bookbt.koplugin/BTstack-LICENSE.txt). По вопросам коммерческого использования обратитесь в BlueKitchen. Не удаляйте уведомления об авторских правах из релиза.
- [miniz](https://github.com/richgel999/miniz/tree/347653fb1b4dec254f71cebe3b6ca40fdaeab458) проверяет EPUB. [Лицензия miniz](bookbt.koplugin/miniz-LICENSE.txt).
- При работе с контроллером MediaTek использован опыт [Kindle HID Passthrough](https://github.com/zampierilucas/kindle-hid-passthrough). Устанавливать его для BookBT не требуется.
- Собственный код BookBT распространяется по [лицензии MIT](LICENSE). Она не заменяет условия сторонних компонентов. Готовая сборка содержит BTstack и предназначена для личного некоммерческого использования.
