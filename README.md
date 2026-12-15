<p align="center">
  <img src="branding/inkogram-1024.png" width="160" alt="Inkogram">
</p>

<h1 align="center">Inkogram Desktop</h1>

<p align="center">Десктопный клиент Telegram с упором на приватность.<br>Основан на <a href="https://github.com/AyuGram/AyuGramDesktop">AyuGram Desktop</a> и <a href="https://github.com/telegramdesktop/tdesktop">Telegram Desktop</a>.</p>

## Что уже есть

- **Своя иконка**: чернильная капля в маске. Заменяет иконку приложения, окна и `.exe`.
- **Тема «Inkogram»**: тёмная тема в чернильно-индиго цветах, добавлена в **Настройки → Настройки чатов → Тема** рядом со стандартными. Чернильный цвет стоит первым в списке акцентов. Файл темы также лежит в `themes/`, его можно применить в любом клиенте Telegram.
- **Окно «О программе»**: название Inkogram Desktop, ссылки на этот репозиторий, упоминание AyuGram и Telegram Desktop, «Разработано gDev».

## Как устроен репозиторий

В репозитории хранятся не все исходники Telegram (это сотни мегабайт), а только изменения Inkogram:

```
UPSTREAM            — какой коммит AyuGram Desktop берётся за основу
patches/            — правки кода (git-патчи)
overlay/            — файлы, которые кладутся поверх исходников (иконки, тема)
themes/             — тема Inkogram отдельным файлом
branding/           — исходник иконки (SVG) и PNG 1024×1024
scripts/prepare.sh  — собирает готовые исходники Inkogram
```

Получить полные исходники:

```bash
scripts/prepare.sh            # результат в ./build-src
```

Дальше сборка идёт так же, как у [Telegram Desktop](https://github.com/telegramdesktop/tdesktop/tree/dev/docs). Для неё нужны свои API ID и API hash с [my.telegram.org](https://my.telegram.org).

## Лицензия

GPL-3.0, как у Telegram Desktop и AyuGram. Подробнее в [LICENSE](LICENSE).

---

Разработано gDev
