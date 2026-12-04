// InfiniTask — безкінечні задачі. Нативна частина для macOS / Linux: файл задач, трей, сповіщення, автозапуск.
#![cfg_attr(not(debug_assertions), windows_subsystem = "windows")]

use std::{fs, path::PathBuf, sync::Mutex};
use tauri::{
    image::Image,
    menu::{Menu, MenuItem, PredefinedMenuItem},
    tray::{MouseButton, MouseButtonState, TrayIcon, TrayIconBuilder, TrayIconEvent},
    AppHandle, Emitter, Manager, State, WindowEvent,
};
use tauri_plugin_autostart::{MacosLauncher, ManagerExt};
use tauri_plugin_notification::NotificationExt;

const ICON_OK: &[u8] = include_bytes!("../icons/tray-ok.png");
const ICON_TASKS: &[u8] = include_bytes!("../icons/tray-tasks.png");
const ICON_OVERDUE: &[u8] = include_bytes!("../icons/tray-overdue.png");
const ICON_APP: &[u8] = include_bytes!("../icons/128x128@2x.png");

struct Tray(Mutex<Option<TrayIcon>>);

/// tasks.txt поруч із програмою = портативний режим, інакше — у теці даних застосунку.
fn data_file(app: &AppHandle) -> PathBuf {
    if let Ok(exe) = std::env::current_exe() {
        if let Some(dir) = exe.parent() {
            let p = dir.join("tasks.txt");
            if p.exists() {
                return p;
            }
        }
    }
    let dir = app.path().app_data_dir().unwrap_or_else(|_| PathBuf::from("."));
    let _ = fs::create_dir_all(&dir);
    dir.join("tasks.txt")
}

#[tauri::command]
fn load_data(app: AppHandle) -> String {
    fs::read_to_string(data_file(&app)).unwrap_or_default()
}

#[tauri::command]
fn save_data(app: AppHandle, text: String) -> Result<(), String> {
    let p = data_file(&app);
    let tmp = p.with_extension("tmp");
    fs::write(&tmp, text.as_bytes()).map_err(|e| e.to_string())?;
    fs::rename(&tmp, &p).map_err(|e| e.to_string())
}

#[tauri::command]
fn data_path(app: AppHandle) -> String {
    data_file(&app).display().to_string()
}

#[tauri::command]
fn platform() -> &'static str {
    std::env::consts::OS
}

#[tauri::command]
fn started_autostart() -> bool {
    std::env::args().any(|a| a == "--autostart")
}

#[tauri::command]
fn notify(app: AppHandle, title: String, body: String) {
    let _ = app.notification().builder().title(title).body(body).show();
}

#[tauri::command]
fn autostart_get(app: AppHandle) -> bool {
    app.autolaunch().is_enabled().unwrap_or(false)
}

#[tauri::command]
fn autostart_set(app: AppHandle, on: bool) -> Result<bool, String> {
    let a = app.autolaunch();
    if on { a.enable() } else { a.disable() }.map_err(|e| e.to_string())?;
    Ok(a.is_enabled().unwrap_or(on))
}

#[tauri::command]
fn set_tray(tray: State<Tray>, count: u32, overdue: u32, tip: String) {
    if let Some(t) = tray.0.lock().unwrap().as_ref() {
        let bytes = if count == 0 { ICON_OK } else if overdue > 0 { ICON_OVERDUE } else { ICON_TASKS };
        if let Ok(img) = Image::from_bytes(bytes) {
            let _ = t.set_icon(Some(img));
        }
        let _ = t.set_tooltip(Some(tip));
        #[cfg(target_os = "macos")]
        let _ = t.set_title(if count > 0 { Some(count.to_string()) } else { None });
    }
}

#[tauri::command]
fn create_desktop_shortcut(app: AppHandle) -> Result<String, String> {
    #[cfg(target_os = "linux")]
    {
        use std::os::unix::fs::PermissionsExt;
        let exe = std::env::var("APPIMAGE").ok().filter(|s| !s.is_empty()).unwrap_or_else(|| {
            std::env::current_exe().map(|p| p.display().to_string()).unwrap_or_else(|_| "infinitask".into())
        });
        let icons = app.path().data_dir().map_err(|e| e.to_string())?.join("icons");
        let _ = fs::create_dir_all(&icons);
        let icon = icons.join("infinitask.png");
        let _ = fs::write(&icon, ICON_APP);
        let desk = app.path().desktop_dir().map_err(|e| e.to_string())?;
        fs::create_dir_all(&desk).map_err(|e| e.to_string())?;
        let file = desk.join("infinitask.desktop");
        let body = format!(
            "[Desktop Entry]\nType=Application\nName=InfiniTask\nComment=Безкінечні задачі — нагадувалка\nExec=\"{}\"\nIcon={}\nTerminal=false\nCategories=Utility;Office;\n",
            exe,
            icon.display()
        );
        fs::write(&file, body).map_err(|e| e.to_string())?;
        let _ = fs::set_permissions(&file, fs::Permissions::from_mode(0o755));
        return Ok(file.display().to_string());
    }
    #[allow(unreachable_code)]
    {
        let _ = app;
        Err("на цій системі ярлик не потрібен — закріпи програму в Dock".into())
    }
}

fn show_main(app: &AppHandle) {
    if let Some(w) = app.get_webview_window("main") {
        let _ = w.unminimize();
        let _ = w.show();
        let _ = w.set_focus();
    }
}

fn main() {
    tauri::Builder::default()
        .plugin(tauri_plugin_single_instance::init(|app, _args, _cwd| show_main(app)))
        .plugin(tauri_plugin_notification::init())
        .plugin(tauri_plugin_autostart::init(MacosLauncher::LaunchAgent, Some(vec!["--autostart"])))
        .manage(Tray(Mutex::new(None)))
        .invoke_handler(tauri::generate_handler![
            load_data, save_data, data_path, platform, started_autostart, notify, autostart_get, autostart_set, set_tray,
            create_desktop_shortcut
        ])
        .setup(|app| {
            let open = MenuItem::with_id(app, "open", "Відкрити InfiniTask", true, None::<&str>)?;
            let new = MenuItem::with_id(app, "new", "Нова задача…", true, None::<&str>)?;
            let widget = MenuItem::with_id(app, "widget", "Закріпити / відкріпити на робочому столі", true, None::<&str>)?;
            let sep = PredefinedMenuItem::separator(app)?;
            let quit = MenuItem::with_id(app, "quit", "Вийти повністю", true, None::<&str>)?;
            let menu = Menu::with_items(app, &[&open, &new, &widget, &sep, &quit])?;
            let tray = TrayIconBuilder::with_id("main")
                .icon(Image::from_bytes(ICON_OK)?)
                .tooltip("InfiniTask")
                .menu(&menu)
                .show_menu_on_left_click(false)
                .on_menu_event(|app, ev| match ev.id().as_ref() {
                    "open" => show_main(app),
                    "new" => {
                        show_main(app);
                        let _ = app.emit("tray-new", ());
                    }
                    "widget" => {
                        show_main(app);
                        let _ = app.emit("tray-widget", ());
                    }
                    "quit" => app.exit(0),
                    _ => {}
                })
                .on_tray_icon_event(|t, ev| {
                    if let TrayIconEvent::Click { button: MouseButton::Left, button_state: MouseButtonState::Up, .. } = ev {
                        show_main(t.app_handle());
                    }
                })
                .build(app)?;
            *app.state::<Tray>().0.lock().unwrap() = Some(tray);
            Ok(())
        })
        .on_window_event(|w, ev| {
            if let WindowEvent::CloseRequested { api, .. } = ev {
                api.prevent_close();
                let _ = w.hide();
            }
        })
        .run(tauri::generate_context!())
        .expect("помилка запуску InfiniTask");
}
