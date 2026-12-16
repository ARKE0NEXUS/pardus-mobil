// Son uygulamalar ekranı (K3.01, DR5.6): ayrı süreç (pardusm-kabuk --son).
// Açık pencereleri yatay kartlar olarak gösterir; dokunarak öne getirir, yukarı kaydırarak
// veya × düğmesiyle kapatır, önemli uygulamaları sabitleyip "Tümünü kapat"tan korur.
#pragma once

#include "cekirdek/son_uygulamalar.h"

#include <QElapsedTimer>
#include <QPointF>
#include <QWidget>

#include <cstdint>

class QHBoxLayout;
class QLabel;
class QMouseEvent;
class QPushButton;
class QScrollArea;
class Pencereler;

// Tek bir açık uygulama kartı: dokunma = öne getir, yukarı sürükleme = kapat
class SonKart : public QWidget
{
    Q_OBJECT

public:
    explicit SonKart(const kabuk::son::Kart &kart, QWidget *ebeveyn = nullptr);
    std::uint32_t kimlik() const { return kart_.kimlik; }

Q_SIGNALS:
    void secildi(std::uint32_t kimlik);
    void kapat_istendi(std::uint32_t kimlik);
    void sabitle_istendi(std::uint32_t kimlik);

protected:
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *olay) override;
    void mouseMoveEvent(QMouseEvent *olay) override;
    void mouseReleaseEvent(QMouseEvent *olay) override;

private:
    kabuk::son::Kart kart_;
    bool surukleniyor_ = false;
    QPointF baslangic_;
    double kayma_y_ = 0.0;
    QElapsedTimer sure_;
};

// Son uygulamalar katman yüzeyi ve D-Bus yüzü (tr.org.pardus.mobil.Son)
class SonUygulamalar : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Son")

public:
    explicit SonUygulamalar(Pencereler *pencereler, bool dbus_bagla = true, QWidget *ebeveyn = nullptr);

    void katmanli(bool k);
    bool katmanli() const { return katmanli_; }
    bool dbus_hazir() const { return dbus_hazir_; }
    void listeyi_yenile(const kabuk::PencereListesi &liste);
    void tumunu_kapat(const kabuk::PencereListesi &liste);
    kabuk::son::SonModel &model() { return model_; }
    const kabuk::son::SonModel &model() const { return model_; }
    int kart_sayisi() const { return kart_sayisi_; }

public Q_SLOTS:
    Q_SCRIPTABLE void Ac();
    Q_SCRIPTABLE void Kapat();
    Q_SCRIPTABLE void Degistir();
    Q_SCRIPTABLE int AcikSayisi() const;

protected:
    void paintEvent(QPaintEvent *) override;
    void keyPressEvent(QKeyEvent *olay) override;

private:
    void kart_secildi(std::uint32_t kimlik);
    void kart_kapat(std::uint32_t kimlik);
    void kart_sabitle(std::uint32_t kimlik);
    void ana_ekrana_don();
    void pencerelerden_yenile();

    Pencereler *pencereler_ = nullptr;
    kabuk::son::SonModel model_;
    QLabel *baslik_ = nullptr;
    QPushButton *tumunu_kapat_ = nullptr;
    QScrollArea *kaydirma_ = nullptr;
    QWidget *serit_ = nullptr;
    QHBoxLayout *serit_duzen_ = nullptr;
    int kart_sayisi_ = 0;
    bool katmanli_ = false;
    bool dbus_hazir_ = false;
};
