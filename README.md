<p align="center">
  <img src="assets/readme/banner.svg" width="100%" alt="Inkogram — десктопный клиент Telegram с упором на приватность">
</p>

<p align="center">
  <a href="https://github.com/gdev49df/inkogram/releases"><img src="https://img.shields.io/badge/Windows-скачать-6A63E0?style=for-the-badge&logo=windows&logoColor=white" alt="Windows"></a>
  <a href="https://github.com/AyuGram/AyuGramDesktop"><img src="https://img.shields.io/badge/основа-AyuGram%20Desktop-2B2766?style=for-the-badge" alt="Основа: AyuGram Desktop"></a>
  <a href="LICENSE"><img src="https://img.shields.io/badge/лицензия-GPL--3.0-2B2766?style=for-the-badge" alt="GPL-3.0"></a>
</p>

<p align="center">
  <img src="https://img.shields.io/badge/C%2B%2B-20-16143A?style=flat-square&logo=cplusplus&logoColor=white" alt="C++20">
  <img src="https://img.shields.io/badge/Qt-6-16143A?style=flat-square&logo=qt&logoColor=white" alt="Qt 6">
  <img src="https://img.shields.io/badge/CMake-сборка-16143A?style=flat-square&logo=cmake&logoColor=white" alt="CMake">
  <img src="https://img.shields.io/github/last-commit/gdev49df/inkogram?style=flat-square&color=6A63E0&label=обновлён" alt="Последнее обновление">
</p>

---

## ✦ Главное в Inkogram

- 🕶 **Приватность в основе.** Размытие превью в списке чатов и очистка ссылок от трекеров. Из AyuGram — режим-призрак, сохранение удалённых сообщений и режим стримера. Дальше: пароль на отдельный чат, скрытая папка и кнопка паники.
- ⚡ **Быстрые ответы.** Отправьте `/команду`, и вместо неё уйдёт заготовленный текст. Без Telegram Premium.
- 🖋 **Свой стиль.** Иконка-капля в маске и тёмная чернильно-индиго тема «Inkogram» прямо в настройках.
- 🧩 **Открытый код.** GPL-3.0, все изменения Inkogram лежат в этом репозитории в виде патчей.

## 🖼 Скриншоты

> Появятся после первой сборки Windows-версии.

## ⚡ Возможности

<p align="center">
  <img src="assets/readme/features.svg" width="100%" alt="Возможности Inkogram">
</p>

<table>
  <tr>
    <td>🟢 <b>Готово</b></td>
    <td>Сделано в Inkogram</td>
  </tr>
  <tr>
    <td>🟢 <b>Новое в v1.1</b></td>
    <td>Последние добавленные функции</td>
  </tr>
  <tr>
    <td>🔵 <b>Из AyuGram</b></td>
    <td>Досталось от основы, работает из коробки</td>
  </tr>
  <tr>
    <td>🟠 <b>В планах</b></td>
    <td>Следующие версии</td>
  </tr>
</table>

## 📦 Установка

<table>
  <tr>
    <td><b>Windows</b></td>
    <td>Portable-версия (zip) в <a href="https://github.com/gdev49df/inkogram/releases">Releases</a>. Распакуйте и запустите <code>Inkogram.exe</code>.</td>
  </tr>
  <tr>
    <td><b>Linux</b></td>
    <td>Пока только сборка из исходников (см. ниже).</td>
  </tr>
</table>

<p align="center">
  <a href="https://github.com/gdev49df/inkogram/releases/latest"><img src="https://img.shields.io/badge/⬇%20Скачать%20для%20Windows-6A63E0?style=for-the-badge" alt="Скачать для Windows"></a>
  <a href="https://github.com/gdev49df/inkogram/releases"><img src="https://img.shields.io/badge/Все%20релизы-2B2766?style=for-the-badge" alt="Все релизы"></a>
</p>

### Как обновиться

Тихой автоустановки в Inkogram нет: клиент не меняет сам себя. Раз в сутки он спрашивает у GitHub, нет ли нового релиза, и сообщает об этом окном с кнопкой «Скачать» (проверку можно отключить или запустить вручную в «Настройках Inkogram» → «Обновления»). Скачайте новый архив из Releases и замените `Inkogram.exe`. Данные аккаунта лежат отдельно от AyuGram, в `%APPDATA%\Inkogram Desktop`, поэтому после замены файла вы остаётесь в аккаунте.

## 🛠 Сборка из исходного кода

### Автосборка на GitHub

Windows-версия собирается в GitHub Actions (workflow **Windows**):

1. Получите API ID и API hash на [my.telegram.org](https://my.telegram.org) → API development tools.
2. Добавьте их в репозиторий как секреты `API_ID` и `API_HASH`: **Settings → Secrets and variables → Actions**.
3. Запустите workflow: **Actions → Windows → Run workflow**. Галочка «Опубликовать релиз» сразу выложит zip в Releases.

Первая сборка долгая: Qt, FFmpeg, WebRTC и другие библиотеки собираются с нуля. Если шаг «Libraries» не уложится в лимит GitHub, перезапустите workflow: собранное сохраняется в кэш, и сборка продолжится с того же места. Следующие сборки идут намного быстрее.

### Локально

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

## ❓ Частые вопросы

<details>
<summary><b>Чем Inkogram отличается от AyuGram?</b></summary>

Inkogram основан на AyuGram и получает все его функции. Сверху добавлены своя иконка и тема, размытие превью, очистка ссылок от трекеров и быстрые ответы без Premium. В следующих версиях — пароль на отдельный чат, скрытая папка и кнопка паники. У Inkogram своя папка данных и не ходит за обновлениями на серверы AyuGram, поэтому он не конфликтует с установленным AyuGram.
</details>

<details>
<summary><b>Где настройки Inkogram?</b></summary>

**Настройки → Inkogram Preferences → Прочее → Inkogram.** Там размытие превью, очистка ссылок и быстрые ответы.
</details>

<details>
<summary><b>Как настроить быстрые ответы?</b></summary>

В настройках Inkogram нажмите «Изменить быстрые ответы» — откроется текстовый файл. Каждая строка: `/команда = текст ответа`, перенос строки внутри ответа — `\n`. Отправьте сообщение, состоящее только из `/команды`, и вместо неё уйдёт текст. Команды ботов, которых нет в файле, работают как обычно.
</details>

<details>
<summary><b>Как скрыть Inkogram от записи экрана?</b></summary>

Включите режим стримера из AyuGram: окно Inkogram перестанет попадать в скриншоты и запись экрана.
</details>

<details>
<summary><b>Как включить тему Inkogram?</b></summary>

**Настройки → Настройки чатов → Тема → Inkogram.** Ещё тему можно применить в любом клиенте Telegram: откройте файл [`themes/Inkogram.tdesktop-theme`](themes/Inkogram.tdesktop-theme).
</details>

<details>
<summary><b>Могут ли заблокировать аккаунт?</b></summary>

Inkogram работает через официальный API Telegram, как и другие сторонние клиенты. Но режим-призрак и сохранение удалённых сообщений расходятся с правилами Telegram, поэтому гарантий нет. Пользуйтесь на свой риск.
</details>

<details>
<summary><b>Это официальный клиент Telegram?</b></summary>

Нет. Inkogram — неофициальный клиент и не связан с Telegram.
</details>

## 💜 Благодарности

- [Telegram Desktop](https://github.com/telegramdesktop/tdesktop) — официальный клиент, основа всего
- [AyuGram Desktop](https://github.com/AyuGram/AyuGramDesktop) — функции приватности и база Inkogram

## 📄 Лицензия

[GPL-3.0](LICENSE), как у Telegram Desktop и AyuGram.

---

<p align="center">Разработано <a href="https://github.com/gdev49df">gDev</a></p>
