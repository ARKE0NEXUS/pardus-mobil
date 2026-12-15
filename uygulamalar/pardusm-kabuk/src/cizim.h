// Kabuğun ortak çizim yardımcıları (Qt Widgets, QPainter).
#pragma once

#include <QColor>
#include <QPainterPath>
#include <QPixmap>
#include <QRectF>

#include <string>

class QPainter;

namespace cizim {

// Kabuğun renkleri (etkileşim prototipi)
inline const QColor ZEMIN{0x08, 0x12, 0x13};
inline const QColor YAZI{0xED, 0xF5, 0xF7};
inline const QColor IKINCIL{0xC3, 0xEA, 0xF1};
inline const QColor VURGU{0x4D, 0xA6, 0xB2};

// SVG yolundan (24×24 alan) QPainterPath; çözülemezse boş yol.
QPainterPath yol(const std::string &d);

// Süperelips ("squircle", |x|^n + |y|^n = 1): yuvarlak dikdörtgenden daha yumuşak köşeli
// simge kutusu. n = 5 iOS/Android uyarlanır simgelerine yakın bir eğri verir.
QPainterPath superelips(const QRectF &r, double n = 5.0);

// 24×24 çizimi `alan`a ölçekleyip çizer (yuvarlak uçlu çizgi; kalınlık 24'lük ölçekte).
void glif(QPainter &p, const std::string &d, const QRectF &alan, const QColor &renk, double kalinlik = 1.8);

// Çizimi bir simge resmine çevirir (arama kutusu düğmeleri için).
QPixmap glif_resmi(const std::string &d, int boy, qreal dpr, const QColor &renk);

// Resmin saydam olmayan her pikselini `renk`e boyar (tek renkli tema simgeleri için).
QPixmap renkle(const QPixmap &kaynak, const QColor &renk);

// Yumuşak gölge: şekli aşağı kaydırıp genişleyen, gittikçe saydamlaşan katmanlarla çizer.
void golge(QPainter &p, const QRectF &r, double kayma = 4.0, int katman = 7, int alfa = 11);

}  // namespace cizim
