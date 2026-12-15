//! Sahne: tek çocuklu kap; çocuğunu ortadan ölçekler ve üstüne karartma çizer.
//! Ana ekrana dönüşte prototipteki "geri çekilmiş ana ekran öne gelir" hareketi
//! (ölçek 0.94 → 1, karartma 0.65 → 0) bununla, yay fiziğiyle oynatılır.

use gtk::glib;
use gtk::subclass::prelude::*;
use gtk::{gdk, graphene, prelude::*};

mod imp {
    use super::*;
    use std::cell::Cell;

    #[derive(Default)]
    pub struct Sahne {
        pub olcek: Cell<f32>,
        pub karartma: Cell<f32>,
    }

    #[glib::object_subclass]
    impl ObjectSubclass for Sahne {
        const NAME: &'static str = "PardusmSahne";
        type Type = super::Sahne;
        type ParentType = gtk::Widget;

        fn class_init(sinif: &mut Self::Class) {
            sinif.set_layout_manager_type::<gtk::BinLayout>();
            sinif.set_css_name("sahne");
        }
    }

    impl ObjectImpl for Sahne {
        fn constructed(&self) {
            self.parent_constructed();
            self.olcek.set(1.0);
        }

        fn dispose(&self) {
            while let Some(c) = self.obj().first_child() {
                c.unparent();
            }
        }
    }

    impl WidgetImpl for Sahne {
        fn snapshot(&self, snapshot: &gtk::Snapshot) {
            let w = self.obj();
            let (gen, yuk) = (w.width() as f32, w.height() as f32);
            let s = self.olcek.get();
            snapshot.save();
            snapshot.translate(&graphene::Point::new(gen / 2.0, yuk / 2.0));
            snapshot.scale(s, s);
            snapshot.translate(&graphene::Point::new(-gen / 2.0, -yuk / 2.0));
            let mut c = w.first_child();
            while let Some(cocuk) = c {
                w.snapshot_child(&cocuk, snapshot);
                c = cocuk.next_sibling();
            }
            snapshot.restore();
            let d = self.karartma.get();
            if d > 0.001 {
                // Prototipin zemin rengi #081213
                snapshot.append_color(
                    &gdk::RGBA::new(8.0 / 255.0, 18.0 / 255.0, 19.0 / 255.0, d),
                    &graphene::Rect::new(0.0, 0.0, gen, yuk),
                );
            }
        }
    }
}

glib::wrapper! {
    pub struct Sahne(ObjectSubclass<imp::Sahne>)
        @extends gtk::Widget,
        @implements gtk::Accessible, gtk::Buildable, gtk::ConstraintTarget;
}

impl Sahne {
    pub fn new(cocuk: &impl IsA<gtk::Widget>) -> Self {
        let s: Self = glib::Object::new();
        cocuk.set_parent(&s);
        s
    }

    pub fn ayarla(&self, olcek: f64, karartma: f64) {
        let i = self.imp();
        i.olcek.set(olcek as f32);
        i.karartma.set(karartma.clamp(0.0, 1.0) as f32);
        self.queue_draw();
    }
}
