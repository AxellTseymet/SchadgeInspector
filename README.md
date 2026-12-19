# SchadgeInspector (v1.5)

Бесплатный локальный сканер файлов и карантин для Windows без подписки.  
Автор и правообладатель: **AxellTseymet** (Copyright © 2026).

## Скачать
- **[Скачать ZIP репозитория, новую версию](https://github.com/AxellTseymet/SchadgeInspector/releases/tag/v1.5)** — архив текущей ветки `main`.

### Как установить и запустить
1. Скачай архив релиза со страницы выше.
2. Распакуй его в обычную папку (не запускай `.exe` напрямую изнутри `.zip`).
3. Запусти `SchadgeInspector.exe`.

## Защита Windows («Неизвестный издатель» / SmartScreen)
Сборка `v1.5` не подписана коммерческим сертификатом, поэтому Windows SmartScreen или браузер могут показать предупреждение при первом запуске:
- В окне SmartScreen нажми **Подробнее → Всё равно выполнить** (если доверяешь источнику).
- При необходимости сними блокировку файла: **ПКМ по `SchadgeInspector.exe` → Свойства → Разблокировать → ОК**.

## Возможности
- Рекурсивное и обычное сканирование выбранных папок и дисков (с кнопкой остановки).
- Проверка файлов: SHA-256, Authenticode, энтропия, сигнатуры заголовков, двойные расширения.
- Локальные списки `hashes_block.txt` и `hashes_allow.txt`.
- Карантин (`Quarantine\`), проверка автозагрузки и экспорт отчёта в UTF-8.

## Лицензия
См. [LICENSE.txt](LICENSE.txt) — все права принадлежат **AxellTseymet**.

## Фотографии
<img width="1920" height="1080" alt="image" src="https://github.com/user-attachments/assets/059fa1c8-3133-416a-b60c-4f7b54636bb4" />
<img width="1920" height="1080" alt="image" src="https://github.com/user-attachments/assets/cd390199-4f8e-42df-9f4b-70618c4bba1f" />
