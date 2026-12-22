# 1.0.0 — first stable public release

- Centered the Statistics Back label in both languages and themes.
- Release header and SFO version 1.0.0 / 01.00, without beta.
- MIT license for original application; preserved separate third-party licenses and complete relink/source bundle.
- New version-specific client/service log names; playback, quick control, buffer policy and playlists unchanged from device-tested 0.6.23.

# 0.6.23 beta — final pre-release device-test candidate

- Two-column settings with direct touch choices for theme, language, buffer size, reconnection attempts and interval. D-pad navigates cards, L/R cycles values, X advances/toggles/opens.
- Wider infinity choice with a compact antialiased 72-byte mask and balanced hint padding.
- Single centered pending-restart warning for crossing the 1 MiB buffer boundary, toggling Quick Control and toggling logging; reversible before app restart.
- Optional foreground local clock; default off, no new polling thread.
- Help sections with rounded cards; Quick Control descriptions and all abbreviated statuses moved to a dedicated help block. Existing incremental scrolling preserved.
- No changes to the previously tested audio/network engine, memory budgets, playlists, or Quick Control module.
- See docs/TEST-0.6.23.md.

# 0.6.22 beta

- Bundle the unchanged Quick Control 0.3 module; optional quick menu control is OFF by default and loaded on app restart when enabled. No taiHEN configuration edits.
- Reserve exact compressed capacity before network/PCM setup and reuse it across station switches and reconnections; release on confirmed idle after 3 seconds or service shutdown. No compressed downgrades; existing 4/5 MiB budget policy unchanged.
- Low free memory after reservation: skip optional PCM extension in 512/1024 KiB mode.
- See docs/TEST-0.6.22.md.

# 0.6.21 beta

- Optional quick menu second line: station name and localized short playback status.
- Fixed-size heartbeat extension, bounded UTF-8/UTF-16 truncation, no new threads or network/audio changes.
- See docs/TEST-0.6.21.md.

# 0.6.20 beta

- Optional Quick Control plugin: native quick menu Previous, Play/Stop, Next; service-side commands and UI sync.
- Keep audio buffers, playlist data, network recovery and main UI behavior from 0.6.19.
- With helper loaded, retain idle background process to allow replay from quick menu.
- See docs/TEST-0.6.20.md.

# 0.6.19 beta

- Adaptive bounded initial reserve and cooperative immediate same-endpoint recovery with separate HTTP/ICY epochs; original PCM preserved.
- Append-only network/buffer diagnostic log.
- Previous/Next controls and initial buffering status in both languages.
- LiveArea/quick menu not available; explanatory note in settings.
- See docs/TEST-0.6.19.md.

# 0.6.18 beta — settings and help polishing

- 32px settings rows with 6px gaps and 20px regular labels; 18px hints attached to their own rows. Scrollable viewport with D-pad reveal, vertical touch swipes and clipped hit tests.
- Added user-supplied whitelist note to the Russian and English help; extended scroll extent without changing other wording.
- No changes to the previously confirmed 4/5 MiB budget and playback/network policy. Version and log names advanced.
- Host regression and static VPK checks passed. Hardware check pending.

# 0.6.17 beta — opt-in background memory

- 4 MiB default; request +1 MiB only for effective 1 MiB buffer at service launch.
- Both transitions between low/high profiles take effect on full app restart; other buffer changes retain next-play behavior.
- Fix network pool at tested 128 KiB for 1 MiB so the larger budget is not spent on adaptive network allocation. No compressed-buffer downshift.
- Remove 2 MiB, migrate old 2 MiB setting to 512 KiB. New minimum-delay label. Settings row height 28 -> 32 px, matching touch hitboxes; fits native display.
- Host and package checks passed; Vita validation pending.

# 0.6.16 beta — 5 MiB background-memory test

- One experimental +1 MiB USER_RW budget request from the gdd background service, only when its observed budget is exactly 4 MiB.
- Query the actual budget before and after; no forced mini-app termination, plugin, repeated request or buffer downgrade.
- No changes to the playback path, configuration, UI layout or assets; version and separate diagnostic log names updated.
- Host and package validation passed; real Vita behavior pending.

# 0.6.15 beta — experimental compressed-buffer build

- Added exact compressed-stream buffers 128/256/512 KiB and 1/2 MiB for HTTP and verified HTTPS, with cooperative read-ahead and back-pressure.
- No compressed-buffer capacity fallback on allocation failure; display memory error. Preserve the default PCM path and existing network resource policies.
- Pending app restart for large increases; decreases and ordinary settings apply next playback; configurable retry delay 3/5/10 s.
- Bilingual inline settings hints; no other functional changes intended. Host and package validation passed; Vita hardware testing pending.

# Изменения
## 0.6.12 — 17.12.2026 (промежуточный тест)
- Гипотеза сетевого MTU: опциональный MSS 1200/1000 при восстановлении, без изменений TLS-доверия, памяти и декодеров. Убраны неподтверждённые предварительное чтение и подавление ICY.
- Оригинальные иконка, LiveArea и окно запуска; название VI-NET RADIO, прежний TITLE_ID.
- Четыре обновлённых начальных плейлиста: 36/97/9/4; пользовательские файлы при обновлении сохранены.
- Проверка на Vita ожидается; не финальный релиз.

## 0.6.11 — 17.12.2026 (промежуточный тест)
- Волна FM: по аппаратным журналам обрыв HTTP после 30–31 КБ, HTTPS после 15–16 КБ, декодирование AAC успешно. Детектор раннего обрыва теперь общий.
- Адаптивное предварительное чтение сжатого тела до 64 КиБ и обслуживание curl при ожидании места PCM, только после раннего обрыва. Без новых потоков и расширения выделенного объёма памяти.
- После повторной ранней остановки: запрос без ICY, опциональная настройка SO_RCVBUF при допустимой ёмкости SceNet. Добавлена диагностика сокета и TLS; ограниченные повторы не сбрасываются из-за стартового burst.
- Тесты двух протоколов с имитированными остановками исходного объёма данных. Прежние UI, настройки, плейлисты и декодеры. Аппаратное подтверждение ожидается.

## 0.6.10 — 17.12.2026 (промежуточный тест)
- По аппаратному журналу 0.6.9: Волна FM дважды остановила поступление данных приблизительно после 16 КБ, декодер AAC и выдача PCM успешны. Для раннего зависания TLS-тела добавлены ограниченное ожидание, полная очистка и альтернативный проверенный TLS 1.2/1.3 профиль в следующем раунде.
- Только в раунде восстановления, при достаточной свободной памяти, допускается SceNet pool 256 КиБ вместо 128 КиБ; без расширения PCM или выделенного объёма памяти приложения.
- Повторный обычный HTTP-запрос после временного отказа использует HTTP/1.0 и свежий DNS. Оригинальная политика 7 секунд, TLS-защита, GUI, декодеры и плейлисты неизменны.
- Диагностика ранней остановки приёма и локальная имитация ситуации с 15 768 байтами. Аппаратное подтверждение ожидается.

## 0.6.9 — 17.12.2026 (промежуточный тест)
- HTTP-потоки используют libcurl, как HTTPS. Отдельный ограниченный кеш адресов, одна попытка свежего DNS при временном отказе; HTTP 301/302/303/307/308, переход на проверенный HTTPS, запрет понижения HTTPS → HTTP.
- Сохранены графика, настройки, плейлисты и декодеры 0.6.8. Политика повторов — прежняя, 7 секунд между полными попытками.
- Диагностика остановки: теги URL, команды остановки, смена станции, подтверждение фокуса STOP.
- Проверка AAC «Волна FM» на ПК: 417 полных ADTS-кадров с ICY, три успешных запуска существующего декодера. На одном сетевом запросе наблюдался тайм-аут. Аппаратная причина остановки остаётся открытой.

## 0.6.8 — 17.12.2026
- Диагностика 0.6.7: длительная передача кадра при IME, повторяющиеся тайм-ауты TLS до декодирования AAC.
- DMA-копирование защищённого кадра с контрольной выборкой и CPU fallback; NEON-заливка, адаптация до 12 FPS только при перегрузке IME. Без расширения памяти.
- Ограниченный кеш проверенных HTTPS-адресов и повтор DNS при их временном отказе; без ослабления TLS и изменения политики переподключения.
- Уточнена статичная информационная рамка RU/EN.
- Обновлённые встроенные плейлисты пользователя: Русские 35, Record Radio 97, DFM Radio 9. DFM — редактируемая стандартная группа перед пользовательской; старые ID и 13 мест для внешних групп сохранены. Уже существующие файлы не перезаписываются.
- Восстановление после повторных разрывов: временные ошибки инициализации сети, потеря синхронизации ранее игравшего потока и 20 секунд без PCM при продолжающемся чтении приводят к полной очистке сети/декодера и повтору по выбранной политике. Сертификаты и критичные ошибки очистки не обходятся.
- VPK собран и статически валидирован; аппаратная проверка ожидается.

## 0.6.7 — 17.12.2026
- Подпись под логированием о диагностическом назначении; компенсация высоты открытых списков.
- Статичная информационная рамка внизу правой колонки о временно недоступных радиостанциях, особенно AAC. Все предупреждения видимы над ней. RU/EN, тёмная/светлая темы.
- Сохранены изменения 0.6.5–0.6.6, без изменений аудио/сети/памяти. Компьютерные тесты и VPK-проверка пройдены; аппаратный тест ожидается.

## 0.6.6 — 17.12.2026
- Последняя строка настроек: RU/EN логирование, выключено на чистой установке, сохраняется, предупреждение о перезапуске.
- Модуль сервиса получает зафиксированный режим запуска UI; одинаковый размер IPC, обе версии запроса покрыты тестами.
- Диагностика UI/сервиса расширена стартовыми настройками, общим временем, статусом батареи и трафиком. Ротация журналов по 1 МиБ, прежние файлы не удаляются при отключении.
- Все графические изменения 0.6.5 сохранены; аппаратный тест ожидается.

## 0.6.5 — 17.12.2026
- Векторная передача выровненного staging-кадра ARM NEON с безопасным прежним fallback и DSB SY перед End; охранные проверки сохранены.
- Частичная перерисовка native IME в существующем кадре, -O2 рендерера, прежние 15 FPS и бюджеты памяти; логи по умолчанию отключены.
- Аппаратная проверка остаточных артефактов при скролле/IME ожидается.

## 0.6.4 — 17.12.2026
- 0.6.3 подтверждена пользователем: дополнительные плейлисты обнаруживаются и исчезают при удалении файла, фоновый звук стабилен, настройки буфера сохраняются. Артефакты при скролле справки требуют оптимизации.
- Инкрементальная отрисовка справки в существующем приватном staging-кадре: сдвиг прежних строк и рендер только открывшейся области; без дополнительного кадра. Попиксельное совпадение с полным рендером в обеих темах/языках, прежняя геометрия.
- Логи UI/сервиса отключены по умолчанию; подключение диагностического режима через обычный файл enable-logs.txt в папке данных при перезапуске. Обмен статусом/командами и сохранение настроек не изменены.
- 15 FPS и защитные проверки framebuffer сохранены. Аппаратная проверка отрисовки ожидается.

## 0.6.3 — 17.12.2026
- Автоматический каталог дополнительных M3U/M3U8, до 16 групп и 256 станций в каждой; поиск, восстановление группы по имени файла, импорт без записи.
- Настройки фактического PCM-буфера HTTP (128/256/512 КиБ с адаптивным уменьшением), HTTPS оставлен 128 КиБ; число повторов 0/3/5/10 или без ограничений, интервал 7 с.
- Справка: двуязычная работа с плейлистами, жирный путь к папке, прокрутка с закреплёнными шапкой и кнопкой закрытия.
- 0.6.2 подтверждена пользователем на Vita: сеть, сенсорная прокрутка, фоновый и заблокированный режимы. 0.6.3 требует аппаратной проверки.

## 0.6.2 — 17.12.2026
- Самостоятельный процессный Net/NetCtl для статуса сети, первоначальный опрос до воспроизведения, повторный опрос раз в 3 с и освобождение при уходе в фон; без аудио-IPC fallback.
- Жесты прокрутки двигают видимую область, в обе стороны во время касания. Свайп не запускает станцию.
- Новая контурная шестерёнка и тонкий выровненный Wi-Fi, группы 20 px. Единственный «Назад» внизу настроек, центрирование подсказок, чистая статистика, отступы справки.
- Сохранены 15 FPS, проигрыватель, данные и настройки; требуется тест на PS Vita.

## 0.6.1 (уточнение интерфейса) — 17.12.2026
- Справка на одной странице: «Управление» без рамок; «О программе» с авторским обращением, контактом и полной английской локализацией.
- Статус эфира и формат прямо под названием станции, над разделителем; область прокрутки трека перемещена ниже разделителя.

## 0.6.1 — 17.12.2026
- Интерфейс 960×544 по согласованному макету: единый слот статуса сети, тонкая батарея, четыре кнопки, справка, крупная карточка станции, 11 строк, без нижних подсказок.
- Раскрывающиеся меню станций и языка, прокрутка длинного трека в существующем буфере, 15 FPS.
- Сенсор включён по умолчанию и отключается в настройках; тап и свайп, без нового потока.
- Wi-Fi определяется по активному SSID и резервному ID; предупреждения и журналы при неизвестном состоянии.
- ARM и host-проверки; подтверждение на консоли ожидается.

## 0.4.14 — 16.12.2026
- 0.4.13 подтверждена на PS Vita: блокировка, разблокировка, автоматическое восстановление потока.
- Экспериментальная обработка подтверждённого завершения владельца фонового сервиса, с быстрым освобождением собственного BGM только при его уничтожении и резервной синхронной процедурой. Обычный STOP и режим воспроизведения не изменены.
- Host-тесты, ARM-сборка и статическая проверка VPK пройдены; аппаратная проверка принудительного закрытия ожидается.

## 0.4.5 — 16.12.2026
- 0.4.4 подтверждена аппаратно: все 5 HTTPS AAC и 3 HTTP MP3 соединения успешны.
- Убрано диагностическое ограничение 5 минут для интернет-радио после проверки владельца сервиса. Защита от устаревших команд, Stop/Close, контроль владельца и таймер локальных диагностических источников сохранены.
- Пройдены host-сценарии 15 минут, проверки остановки и закрытия; VPK собран. Фактическое длительное воспроизведение на Vita требует проверки.

## 0.4.4 — 16.12.2026
- Экспериментальный HTTPS через curl + Mbed TLS; проверка CA, имени, срока сертификата; TLS 1.2/1.3; без downgrade.
- SELECT: HTTPS Radio Record AAC. Бюджет BG 4 МиБ и проверенный HTTP/MP3/AAC сохранены.
- Host HTTP и TLS tests, ARM VPK validation прошли; аппаратная проверка ожидается.

## 0.2.3 — 16.12.2026
- 0.2.2: звук подтверждён, BGM Stop успешен 4 раза, MAIN release BUSY дважды.
- MAIN drain + ограниченный повтор release только BUSY. Громкость тестового PCM 3x, периодический SharedFb refresh 3с вместо 1с, остальные гарантии сохранены.
- Host regression tests пройдены. Пользователь предоставил точный архив SDK; ARM release и статическая проверка VPK успешны с прямым build script без CMake/Ninja. Аппаратный результат ожидается.

## 0.2.2 — 16.12.2026
- 0.2.1: C2-12828-1 до Play. Журнал: только два кадра, 20.24 с активности; дамп: оба потока в DelayThread, stop_reason=0. Точный OS trigger неизвестен.
- Возвращены периодические обновления экрана и cadence 0.2.0; сохранены неизменные аудиотесты BGM/MAIN из 0.2.1. Добавлены символы DWARF в ELF и новый журнал.
- Первым делом аппаратная проверка 45–60 с без ввода. Затем проверка двух аудиоканалов; пока не подтверждены.

## 0.2.1 — 16.12.2026
- 0.2.0: четыре успешных BGM сеанса, 1789 принятых блоков, но тишина и проблема volume OSD.
- Проверяются adoption, частное усиление и конфигурация BGM; явное подключение при необходимости и восстановление только изменённого собственного профиля.
- Диагностический контроль MAIN по △; X BGM, □ Stop. Перерисовка только по событиям/командам; прежние проверки SharedFb.
- Отдельный диагностический лог; прежний Title ID VINET0003. Аппаратный результат 0.2.1 ожидается.

## 0.2.0 — 16.12.2026
- 0.1.4: подтверждены восстановление UI, счётчик, выход и сосуществование с игрой, запущенной до радио; см. аппаратный отчёт.
- Отдельный VPK VINET0003 с синтетическим PCM BGM 48 кГц, независимым worker, Play/Stop и системной громкостью.
- Изолированный лог, диагностика звука и событий питания, освобождение BGM при Stop; сетевой и декодирующий модули не включены.
- ARM-сборка и host-mock тесты прошли; требуются аппаратные тесты T06–T08.

## 0.1.4 — 16.12.2026
- 0.1.3: на устройстве 4 из 5 запусков успешно показали одно изображение; после перехода index 2 -> 1 SDK возвращает два совпадающих адреса, и старый код закрывал приложение.
- Сохранение валидной пары слотов только до закрытия SharedFb; повторное использование известных alias с повторной проверкой Sysmem, запрет при неизвестной паре или смене mapping.
- Отсутствие стартовой пары — ожидание, периодические повторные открытия; периодическое обновление активного интерфейса и счётчик успешных кадров.
- При запуске журнал > 32 КиБ ротируется (предыдущий файл сохраняется в log-system.old.txt).

## 0.1.3 — 16.12.2026
- 0.1.2: два запуска с GetInfo index 1 и SHARED_LAYOUT_OK=0; старый фиксированный фильтр не отражал оба наблюдавшихся состояния.
- Отдельный допуск системного Begin (индексы 1/2) без CPU-записи; после Begin проверяются геометрия, раздельность, диапазоны памяти и права записи обоих слотов через Sysmem.
- Поддержан обратный порядок и раздельные виртуальные отображения без предположения о смежности; запись запрещена при неопределённом или неверном диапазоне.
- Добавлены подробные диагностические события, включая результат Begin и проверки Sysmem. Boot params не изменены.

## 0.1.2 — 16.12.2026
- 0.1.1: два реальных запуска в системном режиме, APP_MODE=3, 8 МиБ USER_RW; GetInfo всегда возвращает index 2, старый фильтр ожидал 0, поэтому приложение штатно завершалось по тайм-ауту.
- Исправлены условие передачи SharedFb и обработка индексов 1/2 после Begin; добавлена детализация в логах. Все ограничения памяти сохранены.
- Системный Title ID сохраняется для обновления 0.1.1, обычный VINET0001 не меняется.

## 0.1.1 — 16.12.2026
- 0.1.0: 8 штатных запусков и выходов подтверждены журналом устройства.
- Отдельный экспериментальный системный VPK VINET0002; AppMgr, SharedFb и диагностические события жизненного цикла.
- Системные boot params, ограниченный heap, проверка буфера, счётчики MARKS/VIEWS, отдельное логирование.
- Новая статическая проверка SELF и host-тесты; аппаратный тест системного режима ещё не пройден.

## 0.1.0 — 16.12.2026
- Начата чистая реализация на C11 (без переноса старого приложения).
- Минимальное обычное приложение, safe SELF, статичный диагностический экран, кнопка X для штатного выхода, журнал.
- Временная оригинальная иконка и фон LiveArea, исправлено автоматическое уменьшение глубины PNG до 2 бит: итоговые изображения индексированные 8-bit.
- Сборка ARM и статические проверки пакета пройдены на отдельной Linux-среде; тесты устройства ожидаются.
- Следующий шаг после T02/T03: отдельно 0.1.1, системный режим и жизненный цикл игры.

## 0.2.4
- Hardware 0.2.3: MAIN release/restart PASS, foreground audio PASS, background
  playback FAIL, volume OSD worse at 0.33 Hz.
- Primary probe: target 30 FPS, Circle toggles 1 FPS, 10ms foreground loop,
  actual rate and independent clock/PCM gap logging; same audio worker.
- Isolated two-process BG probe: separate title, bounded 45-second service,
  cancellation and status IPC, SDK and package validation. No plugins.
  Installation and background execution unverified.

## 0.2.5
- Hardware 0.2.4: foreground OSD at ~25.6 actual FPS and separate-process
  BGM in LiveArea PASS, artifacts and UI stalls FAIL.
- Target 25 FPS, Circle switches 25/30; scheduled frame pacing, private 2 MiB
  staging and guarded copy, no extra detailed frames on playback changes.
- Asynchronous batched UI logging with bounded queue, hold/copy metrics;
  audio and background service path retained, test limit raised to five minutes.
- Same package title IDs; hardware test of 0.2.5 still pending.

## 0.3.0
- Hardware 0.2.8: 15 FPS / volume / rapid Play-Stop passed; background
  in most games, OS limitations with heavy apps and manual Power lock.
- Experimental direct HTTP MPEG1 MP3 producer in BG service; native SceHttp
  and SceAudiodec, bounded PCM buffering and 48 kHz stereo conversion.
- X MP3, Triangle reference BGM tone, Square Stop. Diagnostic five-minute
  lease, 15 FPS default, original process budgets; no system overrides.
- Native implementation compiled/packaged; host tests only, Vita acceptance pending.

## 0.3.1
- Hardware 0.3.0 rejected DNS retry count 0 (0x804311FE). Try 1;
  on invalid optional override, continue with library default.
- Clean source errors now remain resident and can retry MP3 or tone;
  checked native cleanup prevents unsafe dependency release or replay.
- Same URL, graphics/BGM/lease and TitleIDs. Updated IPC/logs 031.
- Added network-control-flow mock and recoverable/fatal error tests.

## 0.3.2
- Hardware 0.3.1: HTTP 200/MP3 framing successful, native decoder
  create unsupported; resident error recovery and BGM tone passed.
- Replaced SceAudiodec with original CC0 minimp3, persistent reservoir,
  exact frame calls, consume buffered complete frames before reading.
- Four real MP3 fixture tests and fragmented HTTP/real decoder integration
  PASS in addition to prior mock scenarios, ARM VPK static checks PASS.
- SDK linker metadata headroom reserved for larger service; no budget change.
- Same 15 FPS, BGM, TitleIDs, station, lease; IPC/logs 032.

## 0.3.3
- 0.3.2: 6/6 HTTP SendRequest timeout, декодер не вызван; контрольный PCM работает.
- Connect/send/recv 10/6/10 с, телеметрия длительности SendRequest.
- R: локальный MP3 из пакета, тот же декодер и BGM без HTTP; X — эфир,
  △ — прежний PCM; 15 FPS и фоновая архитектура сохранены.
- Стартовый watchdog и ожидание Stop/Join согласованы с сетевым ожиданием;
  чистая ошибка остаётся восстанавливаемой; повторный запуск только вручную.
- Логи и IPC 033, прежние TitleID. Диагностическая сборка, не аппаратная приёмка.

## 0.3.4
- 0.3.3 аппаратно подтверждён: локальный MP3, HTTP эфир, фон, Stop/replay,
  Wi-Fi и мобильная сеть (после перезапуска приложения).
- Встроен исходный пользовательский M3U из 32 станций; безопасная первая
  копия в ux0:/data/VINETRADIO/playlist.m3u, пользовательский файл не затирается.
- Список, фокус/играющая станция, вверх/вниз с повтором, X запускает/меняет
  после Stop ACK; Square отменяет pending switch. HTTPS пока не запускается.
- IPC URL snapshot и новые логи 034; сохранены подтверждённый MP3 тракт,
  фоновый сервис, 15 FPS и 5-минутный диагностический предел.

## 0.4.0 (diagnostic)
- 0.3.4 работает на Vita с M3U, фоном, сменой станций, recoverable network error.
- Изолированы AAC-LC ADTS и нативный TLS: L локальный AAC, SELECT Radio Record
  HTTPS/AAC; HTTPS строки теперь экспериментально доступны.
- AAC через SceAudiodec с ограничениями формата; MP3 minimp3 не изменён.
  HTTPS с обязательными проверками CA/имени/сроков, никаких insecure overrides.
- 16 host suites, mock AAC/SSL, реальный MP3 regression, static VPK passed.
  Native AAC/TLS не аппаратно подтверждены. ICY/reconnect следующие 0.4.x.

## 0.4.1 (diagnostic)
- Replace failed native AAC setup with minimal FFmpeg 7.1.5 AAC decoder.
- Support ADTS AAC-LC and implicit SBR/PS using actual PCM rate/channels.
  No claim of real HE-AAC hardware verification yet.
- SELECT uses user-verified HTTP Radio Record URL; L tests local AAC.
- Separate AAC resampling (7350..96000 Hz); unchanged minimp3 + MP3 pipeline.
- Limit unused FFmpeg FFT tables, retain 4 MiB BG memory setting, increase
  only service newlib heap to 1280 KiB. New versioned logs and IPC filenames.
- Host real AAC/MP3 and fragmented HTTP tests; sealed static VPK checks.

## 0.4.2 (HTTP memory regression)
- Hardware 0.4.1: local AAC-LC confirmed; 18 native network allocation
  failures 0x80024302 before HTTP.
- Reduce service heap 1280 -> 1024 KiB, adaptive network pool 1024..128 KiB
  on memory pressure, budget telemetry, no change to 4 MiB BG request.
- Increased queued diagnostic event capacity to avoid losing cleanup events.
- Real MP3/AAC host tests with injected allocation failures and recovery pass.
- HTTPS transport repair deferred; real Vita verification required.

## 0.4.3 (HTTP connection retry)
- Hardware 0.4.2: 768 KiB pool, HTTP AAC-LC+MP3, background and local
  playback confirmed; 7 initial HTTP timeouts recorded.
- Exactly one fresh plain HTTP connection after timeout and verified
  teardown, with 1.5 s cancellable backoff. No retries for SSL failures
  or unsafe cleanup. Keep STARTING across retry; final ERROR on failure.
- Host real AAC/MP3 regression and timeout/Stop/cleanup mocks pass.
- Device retry behavior and modern HTTPS to be verified.

## 0.5.0 — playlist groups and localization (hardware test)
- Three mutually exclusive expandable groups; separate persistent M3U files.
- Record default from user: 97 entries; capacity 128 per group.
- Group-aware add/edit/delete, search across groups, persistent RU/EN and theme.
- Preserve accepted 0.4.14 audio/network/background implementation.
- Diagnostic UI; device acceptance still pending.

## 0.5.1 — native IME live input (hardware test)
- Display live UTF-8 input from IME update events and SDK buffer changes.
- Reserve SDK preedit capacity; preserve field data on cancel/overflow.
- Dedicated native keyboard panel and prompt, diagnostics without text.
- Preserve shared-display ownership guards and validated 0.5.0 playback.

## 0.5.2 — HTTPS recovery (hardware test)
- Prefer fresh network session after a handshake timeout on a previously verified TLS 1.3 origin.
- Longer bounded handshake timeout on reconnect, preserve 7 s retry interval, strict TLS validation.
- Add origin/connection diagnostics without raw URLs; no audio decoder or playlist changes.

## 0.6.0 — intermediate UI + controls
- Main: X selects/opens or plays; START also starts, and stops while playing,
  connecting or reconnecting; Square stops, Circle collapses groups;
  SELECT opens settings; Triangle toggles statistics. No diagnostic station,
  tone, local AAC, or local MP3 button shortcuts or packaged sound files.
  L/R remain page selectors only in the optional fallback text keyboard.
- Compact static antialiased Liberation Sans glyph atlas (Russian/English).
  Both themes use a dark header with white network and battery indicators.
  Network read-only NetCtl query with BG fallback when active; no new network
  pool or change to user settings. Wi-Fi/mobile mapping needs hardware validation.
- Statistics: session cumulative HTTP body bytes (including ICY, excluding
  TCP/TLS overhead); successful full PCM content blocks (excluding underrun
  silence), bitrate, sample rate, codec, channels, UI USER_RW budget usage
  (not full application/service memory). Session counters are cumulative across
  station changes, with a service process-ID boundary; if killed abruptly a
  not-yet-reported tail of <= one status period normally may be absent.
  BG mailbox status layout updated; prior request invalidation retained.
- Retains 0.5.2 HTTPS recovery changes pending console validation.
- Dynamic M3U discovery planned separately. Current group files/settings unchanged.
