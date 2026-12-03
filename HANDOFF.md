# Engineering handoff

> Краткий checkpoint текущей работы. Долговременные правила — в `AGENTS.md`, архитектурные контракты — в `docs/`.

**Updated:** 2026-12-03  
**Integration:** `dev` — [`cd4e7cee`](https://github.com/DIME-TILL-DEATH/EgoApp/commit/cd4e7cee5e7e85b1b79d75d6bf242fb6082aee0)  
**Последнее изменение:** PR [#27](https://github.com/DIME-TILL-DEATH/EgoApp/pull/27) — Windows ARM64 installer/runtime packaging, squash-merged.

## Состояние

- Windows ARM64: native Debug/CTest и Release installer compilation проходят в CI. Проверяем компиляцию и автоматические тесты; физического ARM64-устройства у владельца нет. Не планировать owner-side device validation и не заявлять runtime support.
- Linux Release: размещение и упаковка артефактов через существующий `deploy_linux` уже реализованы; отдельной задачи на перенос Linux-артефактов нет.
- Windows x64: Release packaging собирается в CI, но локальная сборка оставляет staging в build-каталоге вместо существующего каталога проекта `deploy_windows`.
- Media watcher проверен: добавление и удаление файлов обновляет состояние доступности медиа. Отдельная проверка именно кнопки удаления не нужна.

## Оставшиеся работы

- [ ] Windows 10: исправить иконку окна приложения — сейчас отображается стандартная Qt/приложения вместо EgoGIG.
- [ ] Windows Release: перенести generated staging из `build/deploy_windows` в существующий `deploy_windows` в корне проекта, используя принятую структуру `release/` и `bin/`. Не создавать новый каталог `deploy_windows_bin`; сохранить tracked installer resources и redistributables.
- [ ] Устранить предупреждение `-Wunused-result` в `WavConverterShell/core.cpp:63`: результат `QtConcurrent::run()` помечен `nodiscard`, но не используется. Выбрать корректный запуск через `QThreadPool::start(Callable&&)` либо явно управлять возвращаемым future.

## Ограничения

- Windows x64 minimum: Windows 10 1809; ARM64 target: Windows 11 ARM64, experimental.
- Linux baseline: Ubuntu 22.04.
- Qt Multimedia — основной audio path; SoX — legacy. Не менять third-party SoX implementation.
- Новое поведение — через TDD; документацию обновлять в той же логической группе изменений.
