# Сборка Inkogram из исходного кода

## Автосборка на GitHub

Windows-версия собирается в GitHub Actions (workflow **Windows**):

1. Получите API ID и API hash на [my.telegram.org](https://my.telegram.org) → API development tools.
2. Добавьте их в репозиторий как секреты `API_ID` и `API_HASH`: **Settings → Secrets and variables → Actions**.
3. Запустите workflow: **Actions → Windows → Run workflow**. Галочка «Опубликовать релиз» сразу выложит zip в Releases.

Первая сборка долгая: Qt, FFmpeg, WebRTC и другие библиотеки собираются с нуля. Если шаг «Libraries» не уложится в лимит GitHub, перезапустите workflow: собранное сохраняется в кэш, и сборка продолжится с того же места. Следующие сборки идут намного быстрее.

## Локально

В репозитории хранятся не все исходники Telegram (это сотни мегабайт), а только изменения Inkogram:

```
UPSTREAM            — какой коммит AyuGram Desktop берётся за основу
patches/            — правки кода (git-патчи)
overlay/            — файлы поверх исходников (иконки, тема, модуль inkogram/)
themes/             — тема Inkogram отдельным файлом
branding/           — исходник иконки (SVG) и PNG 1024×1024
scripts/prepare.sh  — собирает готовые исходники Inkogram
```

<details>
<summary><b>Получить исходники</b></summary>

```bash
git clone https://github.com/gdev49df/inkogram
cd inkogram
scripts/prepare.sh        # результат в ./build-src
```

Скрипт скачивает AyuGram Desktop на зафиксированном коммите, накладывает патчи из `patches/` и копирует файлы из `overlay/`.
</details>

<details>
<summary><b>API ID и API hash</b></summary>

Для сборки нужны свои ключи. Их выдают на [my.telegram.org](https://my.telegram.org) → API development tools. Чужие ключи использовать нельзя.
</details>

<details>
<summary><b>Windows</b></summary>

Нужны Visual Studio 2022 (C++), Python 3, Git и около 50 ГБ свободного места. Дальше сборка идёт по [инструкции Telegram Desktop для Windows](https://github.com/telegramdesktop/tdesktop/blob/dev/docs/building-win-x64.md), только вместо `tdesktop` используется папка `build-src`.
</details>

<details>
<summary><b>Linux</b></summary>

Сборка идёт по [инструкции Telegram Desktop для Linux](https://github.com/telegramdesktop/tdesktop/blob/dev/docs/building-linux.md), только вместо `tdesktop` используется папка `build-src`.
</details>


