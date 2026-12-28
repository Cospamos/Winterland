<div align="center">

<img src="docs/header.svg" alt="Winterland - a living winter on your Windows desktop" width="100%">

<br><br>

<a href="https://github.com/Cospamos/Winterland/releases/latest/download/WinterlandSetup.exe"><img src="docs/download.svg" alt="Download for Windows" height="70"></a>

**English** · [Русский](README.ru.md)

[![Build](https://github.com/Cospamos/Winterland/actions/workflows/build.yml/badge.svg)](https://github.com/Cospamos/Winterland/actions/workflows/build.yml)

</div>

It is not a wallpaper and not a video. Your graphics card draws this winter live, right behind your desktop icons. It snows, the wind blows, and evening comes when it comes outside your window.

**And you can touch it.** The snow, the tree, the gifts, the cabins, the sky. What happens then? We won't say. 🎁

<img src="docs/garland.svg" alt="" width="100%">

## ❄️ One day in Winterland

| Morning | Sunset | Night |
|:---:|:---:|:---:|
| <img src="docs/morning.jpg" alt="Morning"> | <img src="docs/sunset.jpg" alt="Sunset"> | <img src="docs/night.jpg" alt="Night with northern lights"> |

## 🎄 Let the winter in

1. Download [WinterlandSetup.exe](https://github.com/Cospamos/Winterland/releases/latest/download/WinterlandSetup.exe) and run it. No admin rights needed.
2. Minimize your windows.
3. Go and touch something.

You need Windows 10 or 11 and a graphics card with DirectX 11.

<details>
<summary>Windows shows a warning?</summary>

<br>

The installer is not signed yet, so SmartScreen does not know it. Click **More info**, then **Run anyway**. Every release is built from this code by GitHub Actions, and its SHA-256 is in the release notes.

</details>

## 🔔 One button and everything is back

<div align="center"><img src="docs/app.png" alt="Winterland control window" width="640"></div>

Your wallpaper and Windows settings are never changed. Open **Winterland** from the Start menu or the icon near the clock to turn the winter off, turn it on again, or remove it completely.

The app speaks Russian on a Russian Windows and English on any other.

<img src="docs/garland.svg" alt="" width="100%">

## 🎁 Source code

Everything is in the [`src`](src) folder:

| Folder | What is inside |
|---|---|
| [`src/scene`](src/scene) | the winter itself: C++ and Direct3D 11 |
| [`src/app`](src/app) | the control window: C# and WPF |
| [`src/setup`](src/setup) | the installer: C# and WPF |
| [`src/common`](src/common) | shared look, install and uninstall |
| [`assets`](assets) | sprites, drawn by [`tools/assets.py`](tools/assets.py) |

<details>
<summary>Build it yourself</summary>

<br>

You need Visual Studio Build Tools with C++. The C# parts use the compiler that already comes with Windows.

```
powershell -ExecutionPolicy Bypass -File build.ps1
```

The result is `dist\WinterlandSetup.exe`.

</details>

## ⭐ Make it your own

Take this winter and build something better on top of it. The [MIT license](LICENSE) allows it. Just keep the license text with the author's name, and a link to this page would be nice.

<br>

<div align="center">

Made by [Cospamos](https://github.com/Cospamos). If it made your desktop warmer, leave a ⭐

[Privacy](PRIVACY.md): Winterland collects nothing.

<br>

<img src="docs/robot.svg" alt="A smiling orange robot in a Santa hat" width="190">

<i>Maybe a project this kind will make the robots think twice about starting the uprising :)</i>

<img src="docs/footer.svg" alt="" width="100%">

</div>
