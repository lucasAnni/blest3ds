#!/bin/bash
# Сборка Блестяшек 3DS. Запуск: C:\devkitPro\msys2\usr\bin\bash.exe -lc "cd <папка> && ./build.sh"
# tex3ds пишет в .d-файл абсолютный путь, а кириллица в пути ломает make — удаляем его перед сборкой.
cd "$(dirname "$0")"
rm -f build/*.d
make "$@"
