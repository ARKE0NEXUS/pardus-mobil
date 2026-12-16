use adw::prelude::*;
use gtk::glib;

use crate::i18n::tr;
use crate::system;

pub fn build() -> gtk::Box {
    let container = gtk::Box::new(gtk::Orientation::Vertical, 12);
    container.set_margin_top(12);
    container.set_margin_bottom(12);
    container.set_margin_start(12);
    container.set_margin_end(12);

    let summary = gtk::Label::builder()
        .label(tr(
            "Inspects modem, SIM, mobile data, Wi-Fi, audio, Bluetooth, battery, sensors, and security without changing settings. Attach this report when filing bugs.",
        ))
        .wrap(true)
        .xalign(0.0)
        .build();
    container.append(&summary);

    let run_btn = gtk::Button::builder()
        .label(tr("Generate diagnostic report"))
        .halign(gtk::Align::Center)
        .build();
    run_btn.add_css_class("suggested-action");
    run_btn.add_css_class("pill");
    container.append(&run_btn);

    let report_view = gtk::TextView::builder()
        .editable(false)
        .monospace(true)
        .wrap_mode(gtk::WrapMode::WordChar)
        .build();
    let scroller = gtk::ScrolledWindow::builder()
        .vexpand(true)
        .child(&report_view)
        .build();
    scroller.add_css_class("card");
    container.append(&scroller);

    run_btn.connect_clicked(move |btn| {
        btn.set_sensitive(false);
        btn.set_label(tr("Checking…"));
        report_view.buffer().set_text("");
        let btn = btn.clone();
        let report_view = report_view.clone();

        glib::spawn_future_local(async move {
            let report = gtk::gio::spawn_blocking(system::generate_diagnostics_report)
                .await
                .unwrap_or_else(|_| tr("Failed to launch diagnostic tool.").to_string());
            report_view.buffer().set_text(&report);
            btn.set_label(tr("Re-run checks"));
            btn.set_sensitive(true);
        });
    });

    container
}
