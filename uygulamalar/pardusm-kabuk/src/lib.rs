//! Pardus Mobil kabuğunun çizimden bağımsız çekirdeği.
//!
//! GTK ya da Wayland gerektirmez; böylece davranış birim testleriyle sabitlenir ve aynı
//! kod ileride kabuğun öteki süreçlerinde (son uygulamalar, panel) ve compositor'ün
//! hareket yorumunda kullanılır. Mimari: docs/KABUK-TASARIM.md.

pub mod duzen;
pub mod hareket;
pub mod metin;
pub mod yay;
