<div align="center">

<img src="assets/icon512.png" width="112" alt="InfiniTask">

# InfiniTask

### ∞ Безкінечні задачі — утиліта-нагадувалка для Windows, macOS і Linux

Задачі, які повторюються щодня, щотижня, щомісяця й щороку, з часом виконання та підзадачами.
Висять на виду, доки не поставиш галочку. Працює повністю локально: без хмари, акаунтів та інтернету.

[![Реліз](https://img.shields.io/github/v/release/Askisan/infinitask?label=%D1%80%D0%B5%D0%BB%D1%96%D0%B7&color=2F6FEB)](https://github.com/Askisan/infinitask/releases/latest)
[![Збірка](https://img.shields.io/github/actions/workflow/status/Askisan/infinitask/release.yml?label=%D0%B7%D0%B1%D1%96%D1%80%D0%BA%D0%B0)](https://github.com/Askisan/infinitask/actions)
![Платформи](https://img.shields.io/badge/Windows%20%7C%20macOS%20%7C%20Linux-7C4DFF)
[![Ліцензія MIT](https://img.shields.io/badge/%D0%BB%D1%96%D1%86%D0%B5%D0%BD%D0%B7%D1%96%D1%8F-MIT-1E9E5A)](LICENSE)

<img src="docs/preview.png" alt="Скриншоти InfiniTask" width="100%">

</div>

## ⬇️ Завантажити

| Система | Файл | Як запустити |
|---|---|---|
| **Windows 7 / 10 / 11** | [`InfiniTask-Windows-x64.exe`](https://github.com/Askisan/infinitask/releases/latest/download/InfiniTask-Windows-x64.exe) | Просто запусти. Один файл, нічого встановлювати не треба |
| **macOS 10.15+** (Intel і Apple Silicon) | [`InfiniTask-macOS-universal.dmg`](https://github.com/Askisan/infinitask/releases/latest/download/InfiniTask-macOS-universal.dmg) | Перетягни InfiniTask у «Програми» (див. примітку нижче) |
| **Linux** (будь-який дистрибутив) | [`InfiniTask-Linux-x86_64.AppImage`](https://github.com/Askisan/infinitask/releases/latest/download/InfiniTask-Linux-x86_64.AppImage) | `chmod +x InfiniTask-Linux-x86_64.AppImage` і запусти |
| **Ubuntu / Debian / Mint** | [`InfiniTask-Linux-amd64.deb`](https://github.com/Askisan/infinitask/releases/latest/download/InfiniTask-Linux-amd64.deb) | `sudo apt install ./InfiniTask-Linux-amd64.deb` |

Усі версії: [сторінка релізів](https://github.com/Askisan/infinitask/releases).

> **Windows:** при першому запуску SmartScreen може написати «невідомий видавець». Натисни **Докладніше → Виконати однаково**.
>
> **macOS:** програма не підписана сертифікатом Apple, тому при першому запуску macOS може її заблокувати. Відкрий її правим кліком → **Відкрити**. Якщо пише «пошкоджено», виконай у Терміналі:
> ```bash
> xattr -cr /Applications/InfiniTask.app
> ```

## ✨ Можливості

- **Задача висить, доки не виконаєш.** Поставив галочку, і вона зникла. Випадково? Внизу є «Повернути» (або Ctrl/⌘+Z).
- **Безкінечні повтори:**
  - один раз (можна з крайнім терміном);
  - щодня;
  - щотижня (будь-які дні: Пн, Ср, Пт… або «Будні»);
  - щомісяця (число; якщо в місяці менше днів, то в останній день);
  - щороку (дні народження, річниці, звіти).
- **Час виконання**, наприклад *з 11:00 до 12:00*:
  - до 11:00 задача в групі «Сьогодні», з 11:00 у групі **«Зараз»**, і приходить нагадування;
  - якщо о 12:00 не виконана, приходить «Час вийшов», і задача червоніє.
- **Підзадачі.** Наприклад, «Відправити файл» → Іванову, Петренку, Сидоренко. Кожну відмічаєш окремо (лічильник 1/3), коли відмічені всі, головна задача закривається сама.
- **Розумний список:**
  - групи «Прострочено», «Зараз», «Сьогодні», «Згодом», «Без терміну»;
  - пропущені повторювані задачі не губляться, а червоніють.
- **Нагадування** кожні 5 хв … 2 год. Можна, щоб вікно саме виринало на передній план.
- **Значок у треї** з числом невиконаних задач (червоний, якщо є прострочені). На macOS число видно поруч зі значком у рядку меню.
- **Віджет на робочому столі.** Кнопка-шпилька закріплює вікно на робочому столі під усіма вікнами, без кнопки на панелі задач, зі своїм місцем і розміром.
- **3 теми:** світла, темна, системна (сама перемикається разом із системою).
- **Прозорість** вікна 30–100%.
- **Автозапуск** разом із системою і **ярлик на робочому столі** в один клік.
- **Портативність.** Поклади порожній `tasks.txt` поруч із програмою, і задачі зберігатимуться в ньому (зручно на флешці).
- **Один формат файлу на всіх системах.** Задачі можна переносити між Windows, macOS і Linux, просто скопіювавши `tasks.txt`.

## ⌨️ Гарячі клавіші

| Дія | Windows / Linux | macOS |
|---|---|---|
| Нова задача | Ctrl+N або Insert | ⌘N |
| Повернути виконану / видалену | Ctrl+Z | ⌘Z |
| Зберегти задачу | Enter | Enter |
| Назад / скасувати | Esc | Esc |

## 📁 Де зберігаються задачі

| Система | Шлях |
|---|---|
| Windows | `%APPDATA%\InfiniTask\tasks.txt` |
| macOS | `~/Library/Application Support/com.infinitask.app/tasks.txt` |
| Linux | `~/.local/share/com.infinitask.app/tasks.txt` |

Це звичайний текстовий файл (UTF-8, поля через табуляцію). Його можна копіювати, бекапити й синхронізувати.
Задачі зі старої версії «Задачник» на Windows переносяться автоматично.

## 🛠 Збірка з вихідного коду

Проєкт складається з двох частин:

```
windows/   нативна Windows-версія: C++ / Win32 + GDI+, один exe ≈ 450 КБ без залежностей
desktop/   версія для macOS і Linux: Tauri 2 (Rust) + HTML/CSS/JS без фреймворків
```

**Windows exe** (з Linux або MSYS2, потрібен MinGW-w64):
```bash
sh windows/build.sh
```

**macOS / Linux** (потрібні Node.js 18+ та Rust; на Linux ще `libwebkit2gtk-4.1-dev libayatana-appindicator3-dev librsvg2-dev`):
```bash
cd desktop && npm install && npx tauri build
```

Усі платформи збираються автоматично через GitHub Actions ([`.github/workflows/release.yml`](.github/workflows/release.yml)) при кожному пуші. Новий реліз: **Actions → «Збірка та реліз» → Run workflow** (вказати версію, напр. `v2.0.1`) або пуш тега `v*`.

## 📄 Ліцензія

[MIT](LICENSE). Користуйся, змінюй і поширюй вільно.
