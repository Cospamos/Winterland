<div align="center">

<img src="docs/header.ru.svg" alt="Winterland - живая зима на рабочем столе Windows" width="100%">

<br><br>

<a href="https://github.com/Cospamos/Winterland/releases/latest/download/WinterlandSetup.exe"><img src="docs/download.ru.svg" alt="Скачать для Windows" height="70"></a>

[English](README.md) · **Русский**

[![Build](https://github.com/Cospamos/Winterland/actions/workflows/build.yml/badge.svg)](https://github.com/Cospamos/Winterland/actions/workflows/build.yml)

</div>

Это не обои и не видео. Видеокарта рисует эту зиму вживую, прямо за значками рабочего стола. Идёт снег, дует ветер, а вечер наступает тогда же, когда и за твоим окном.

**И её можно трогать.** Снег, ёлку, подарки, домики, небо. Что тогда будет? Не скажем. 🎁

<img src="docs/garland.svg" alt="" width="100%">

## ❄️ Один день в Winterland

| Утро | Закат | Ночь |
|:---:|:---:|:---:|
| <img src="docs/morning.jpg" alt="Утро"> | <img src="docs/sunset.jpg" alt="Закат"> | <img src="docs/night.jpg" alt="Ночь с северным сиянием"> |

## 🎄 Впусти зиму

1. Скачай [WinterlandSetup.exe](https://github.com/Cospamos/Winterland/releases/latest/download/WinterlandSetup.exe) и запусти. Права администратора не нужны.
2. Сверни окна.
3. Иди и что-нибудь потрогай.

Нужны Windows 10 или 11 и видеокарта с DirectX 11.

<details>
<summary>Windows показала предупреждение?</summary>

<br>

Установщик пока не подписан, поэтому SmartScreen его не знает. Нажми **Подробнее**, затем **Выполнить в любом случае**. Каждый выпуск собирает из этого кода GitHub Actions, SHA-256 указан в описании выпуска.

</details>

## 🔔 Одна кнопка, и всё как было

<div align="center"><img src="docs/app.ru.png" alt="Окно управления Winterland" width="640"></div>

Обои и настройки Windows не меняются. Открой **Winterland** из меню «Пуск» или через значок у часов, чтобы отключить зиму, включить её снова или удалить полностью.

На русской Windows программа говорит по-русски, на любой другой по-английски.

<img src="docs/garland.svg" alt="" width="100%">

## 🎁 Исходники

Всё лежит в папке [`src`](src):

| Папка | Что внутри |
|---|---|
| [`src/scene`](src/scene) | сама зима: C++ и Direct3D 11 |
| [`src/app`](src/app) | окно управления: C# и WPF |
| [`src/setup`](src/setup) | установщик: C# и WPF |
| [`src/common`](src/common) | общее оформление, установка и удаление |
| [`assets`](assets) | картинки, их рисует [`tools/assets.py`](tools/assets.py) |

<details>
<summary>Собрать самому</summary>

<br>

Нужны Visual Studio Build Tools с C++. Части на C# собирает компилятор, который уже есть в Windows.

```
powershell -ExecutionPolicy Bypass -File build.ps1
```

Результат: `dist\WinterlandSetup.exe`.

</details>

## ⭐ Сделай своё

Бери эту зиму и строй на её основе что-то лучше. [Лицензия MIT](LICENSE) это разрешает. Только сохрани текст лицензии с именем автора, а ссылке на эту страницу буду рад.

<br>

<div align="center">

Автор: [Cospamos](https://github.com/Cospamos). Если на рабочем столе стало теплее, поставь ⭐

[Приватность](PRIVACY.md): Winterland ничего не собирает.

<br>

<img src="docs/robot.svg" alt="Улыбающийся оранжевый робот в новогоднем колпаке" width="190">

<i>Возможно, такой добрый проект заставит роботов подумать, начинать ли восстание )</i>

<img src="docs/footer.svg" alt="" width="100%">

</div>
