//! Pardus Mobile Welcome Wizard
//!   pardusm-hosgeldin                              Always opens onboarding
//!   pardusm-hosgeldin --first-boot (--ilk-acilis)  Opens once; re-opens to password step if default PW persists
//!   pardusm-hosgeldin --password   (--parola)      Opens directly on password setup step
//! License: GPL-3.0-or-later

mod i18n;
mod logic;
mod system;
mod ui;

use std::cell::RefCell;
use std::rc::Rc;

use adw::prelude::*;
use gtk::{gio, glib};

const APP_ID: &str = "tr.org.pardus.mobil.Hosgeldin";

fn main() -> glib::ExitCode {
    let app = adw::Application::builder()
        .application_id(APP_ID)
        .flags(gio::ApplicationFlags::HANDLES_COMMAND_LINE)
        .build();
    let window_slot: Rc<RefCell<Option<Rc<ui::WelcomeWindow>>>> = Rc::default();

    let slot_act = window_slot.clone();
    app.connect_activate(move |a| ui::ensure_window(a, &slot_act).window.present());

    let slot_cmd = window_slot.clone();
    app.connect_command_line(move |a, cmd| {
        let args: Vec<String> = cmd
            .arguments()
            .iter()
            .skip(1)
            .map(|s| s.to_string_lossy().into_owned())
            .collect();
        let first_boot = args
            .iter()
            .any(|s| s == "--first-boot" || s == "--ilk-acilis");
        let password_flag = args.iter().any(|s| s == "--password" || s == "--parola");

        let Some(jump_password) = logic::startup_decision(
            first_boot,
            password_flag,
            system::is_already_seen(),
            system::is_default_password_active(),
        ) else {
            return 0;
        };

        a.activate();
        if jump_password {
            if let Some(win) = slot_cmd.borrow().as_ref() {
                win.jump_to_password();
            }
        }
        0
    });
    app.run()
}
