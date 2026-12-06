# Panel Foundry

[English](README.md)

Panel Foundry представляет собой библиотеку для плагинов к Workers & Resources: Soviet Republic. С ней можно добавлять элементы в интерфейс игры.

Библиотека рассчитана на 64-битную Steam-версию игры 1.2.0.9 и TesmioLoader 0.4.6.

В открытой республике нажмите Ctrl+Shift+I и наведите курсор на элемент интерфейса. Инспектор покажет адреса вызовов, которые удалось определить.

- The Republic Ledger добавляет меню активных модов и их настроек. [Репозиторий](https://github.com/MangoTCF/republic-ledger/blob/main/README.ru.md)
- Housing Exchange добавляет кнопки заселения в панели жилых домов. [Репозиторий](https://github.com/MangoTCF/housing-exchange/blob/main/README.ru.md)
- Republic Search находит здания и транспорт по **Ctrl+F**. [Репозиторий](https://github.com/MangoTCF/republic-search)
- Stockroom добавляет настройки пополнения в окна зданий. [Репозиторий](https://github.com/MangoTCF/stockroom)

## Установка

1. Установите [TesmioLoader](https://steamcommunity.com/sharedfiles/filedetails/?id=3773169177&l=russian) по инструкции на странице загрузчика.
2. Подпишитесь на [Panel Foundry](https://steamcommunity.com/sharedfiles/filedetails/?id=3848398706&l=russian). Запустите игру через TesmioLauncher и включите плагин.
3. Если вы уже копировали эти DLL вручную, уберите старые копии из `tesmioloader/plugins/`. Тогда загрузчик будет брать обновления из Мастерской.

## Сборка из исходников

На Linux понадобятся установленная игра, Python 3 с Capstone и pefile, а также `clang++`, `clang`, `lld-link` и `llvm-dlltool`.

```sh
./build.sh /path/to/SovietRepublic
```

Скрипт читает исполняемые файлы вашей копии игры и сохраняет профиль вызовов и `wrsr_gui.dll` в `build/`. Для ручной установки скопируйте DLL в `tesmioloader/plugins/`.

Документация для разработчиков на английском.

- [API меню и вызовов интерфейса](docs/architecture.md)
- [Карта интерфейса](docs/gui-map/README.md) и [утилита поиска вызовов](docs/extractor.md)
- [Привязки для C, C++, Rust и Python](docs/bindings.md)
- [Готовые примеры меню, панели жилого здания и панели строительства](examples/README.md)
- [API строительной панели и языка интерфейса](docs/construction.md)

Код распространяется по [GPL-3.0](LICENSE).

Совместим с [Republic UI](https://steamcommunity.com/sharedfiles/filedetails/?id=3851990205&l=russian) при любом порядке загрузки.
