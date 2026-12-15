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

- 🕶 **Приватность в основе.** Режим-призрак, сохранение удалённых сообщений и режим стримера из AyuGram. Дальше: пароль на отдельный чат, скрытая папка и кнопка паники.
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
    <td>Установщик и portable-версия в <a href="https://github.com/gdev49df/inkogram/releases">Releases</a>. Первый релиз появится после настройки автосборки.</td>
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

## 🛠 Сборка из исходного кода

В репозитории хранятся не все исходники Telegram (это сотни мегабайт), а только изменения Inkogram:

```
UPSTREAM            — какой коммит AyuGram Desktop берётся за основу
patches/            — правки кода (git-патчи)
overlay/            — файлы поверх исходников (иконки, тема)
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

Inkogram основан на AyuGram и получает все его функции. Сверху добавлены своя иконка, тема и, в следующих версиях, функции приватности, которых в AyuGram нет: пароль на отдельный чат, скрытая папка и кнопка паники.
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
