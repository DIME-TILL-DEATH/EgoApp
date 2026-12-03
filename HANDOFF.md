# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev`  
**Active branch:** `fix/windows-release-icon-concurrency`  
**Code baseline:** [`0198331`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/0198331404d871a48848f81c4097e8863a3d91b4)

## Состояние

- Windows Release: main app, converter executable и converter DLL теперь собираются непосредственно в корневой `deploy_windows/release/`; установщик — в `deploy_windows/bin/`. Debug и промежуточные файлы остаются в build-каталоге. Ресурсы и tracked VC++ redistributables остаются на своих местах.
- Windows application icon: EgoGIG ICO добавлен в Qt resources и явно назначен через `QGuiApplication::setWindowIcon()`. Контракт проверяется Windows ARM64 CI script; визуальное подтверждение на Windows 10 ещё не выполнено.
- WavConverter: `QtConcurrent::run()` future хранится в `Core`; деструктор ждёт завершения worker, повторный запуск во время активной конвертации отклоняется. Добавлен тест асинхронного завершения с test resampler.
- Linux Release staging через `build/deploy_linux` не менялся — оно уже реализовано.
- Windows ARM64 остаётся experimental: проверяем native compilation, автоматические тесты и installer compilation в CI. Физического ARM64-устройства у владельца нет; не планировать owner-side device validation и не заявлять runtime support.
- Media watcher проверен: добавление и удаление файлов обновляет состояние доступности медиа. Отдельная проверка кнопки удаления не нужна.

**CI:** run [47101791316](https://github.com/DIME-TILL-DEATH/EgoApp/actions/runs/47101791316) проверяет code baseline выше; локальный Qt build в этой сессии не запускался.

## Оставшаяся проверка

- [ ] Windows 10: визуально подтвердить, что окно приложения использует EgoGIG icon после чистой Release-сборки.

## Ограничения

- Windows x64 minimum: Windows 10 1809; ARM64 target: Windows 11 ARM64, experimental.
- Linux baseline: Ubuntu 22.04.
- Qt Multimedia — основной audio path; SoX — legacy. Не менять third-party SoX implementation.
- Новое поведение — через TDD; документацию обновлять в той же логической группе изменений.
