// Ana ekrandaki uygulama simgesi: süperelips kutu, simge ve ad.
// Basınca yayla küçülür, ilk açılışta sırayla yaylı bir girişle belirir.
#pragma once

#include "masaustu.h"
#include "yay.h"

#include <QAbstractButton>
#include <QElapsedTimer>
#include <QIcon>
#include <QTimer>

class QPainter;

class SimgeDugmesi : public QAbstractButton
{
    Q_OBJECT

public:
    static constexpr int KUTU = 60;  // telefonda kutu kenarı (mantıksal px); ölçekle büyür
    static constexpr int PAY = 12;   // önbellek resminde gölge payı (ölçekle büyür)

    explicit SimgeDugmesi(kabuk::masaustu::Uygulama u, QWidget *ebeveyn = nullptr);

    const kabuk::masaustu::Uygulama &uygulama() const { return u_; }
    QColor renk() const { return renk_; }
    QSize sizeHint() const override;
    // Kutunun düğme içindeki yeri
    QRectF kutu() const;
    // Kutunun gölgesiz çizimi (açılış geçişinde kullanılır), kutu boyunda
    QPixmap yuz(qreal dpr) const;
    // İlk açılışta, gecikmeden sonra küçükten büyüyerek ve belirerek gelir
    void giris(int gecikme_ms);
    // Ekran boyutuna göre ölçek: telefon 1, tablet 1.25, akıllı tahta 1.5
    void olcekle(double o);
    double olcek() const { return o_; }

protected:
    void paintEvent(QPaintEvent *) override;

private:
    enum class Tur { Cizim, Sembolik, Renkli, Harf };

    QPixmap onbellek(qreal dpr) const;
    void icerik(QPainter &p, const QRectF &k, qreal dpr) const;
    void canlandir();
    void adim();

    kabuk::masaustu::Uygulama u_;
    QString ad_;
    QColor renk_;
    Tur tur_ = Tur::Harf;
    std::string cizim_;
    QIcon simge_;
    mutable QPixmap onbellek_;
    mutable qreal onbellek_dpr_ = 0;
    double o_ = 1.0;

    kabuk::Yay yay_;
    kabuk::Yay yumusak_{220.0, 1.0};
    kabuk::Deger olcek_{1.0, 1.0};
    kabuk::Deger gorunurluk_{1.0, 1.0};
    QTimer zaman_;
    QElapsedTimer saat_;
};
