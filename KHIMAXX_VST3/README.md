# KHIMAXX Synth — VST3 для FL Studio

Движок звука написан на C++ (`Source/Synth.h`), интерфейс — тот же самый HTML (`ui/index.html`),
он показывается внутри плагина через WebView2 (JUCE 8).

## Как получить KHIMAXX.vst3 (без установки компилятора)
1. Создай на github.com пустой репозиторий и загрузи в него всё содержимое этой папки
   (вместе с папкой `.github`).
2. Открой вкладку **Actions** → сборка **Build KHIMAXX VST3** запустится сама (или нажми *Run workflow*).
   Занимает ~10–15 минут.
3. Когда сборка зелёная, открой её и скачай артефакт **KHIMAXX-VST3** → внутри `KHIMAXX_VST3.zip`.
4. Распакуй, положи папку `KHIMAXX.vst3` в `C:\Program Files\Common Files\VST3\`.
5. FL Studio → *Options → Manage plugins → Find installed plugins* (Start scan). Плагин появится как **KHIMAXX**
   в списке инструментов.

## Требования
- Windows 10/11 x64 и Microsoft Edge WebView2 Runtime (есть в Windows 11 и в большинстве Windows 10).
- Шрифты интерфейса подгружаются из Google Fonts, без интернета подставятся запасные.

## Локальная сборка (если есть Visual Studio 2022 + CMake)
    cmake -B build -G "Visual Studio 17 2022" -A x64
    cmake --build build --config Release --target KHIMAXX_VST3

## Устройство
- MIDI из FL Studio и экранная клавиатура играют один и тот же движок.
- Любое движение ручек и выбор пресета отправляются из интерфейса в движок; состояние сохраняется в проекте FL.
- Громкость пресетов выравнивается автоматически при выборе пресета.
- `tests/dsp_test.cpp` — проверка движка (все пресеты без NaN/клиппинга, треск Lofi Keys гаснет вместе с нотой):
      g++ -O2 -std=c++17 tests/dsp_test.cpp -o dsp_test && ./dsp_test
