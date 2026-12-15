// Gezinme çubuğu: alt kenarda ince şerit ve tutamaç; ayrı bir süreç (pardusm-kabuk --gezinme).
// Hızlı yukarı fırlatma = ana ekran (pencereler küçülür), yana kaydırma = yandaki uygulama.
// Tutamaç parmağı izler, bırakınca yayla yerine döner. Karar: kabuk_cekirdek::hareket.
#pragma once

#include "hareket.h"
#include "yay.h"

#include <QElapsedTimer>
#include <QTimer>
#include <QWidget>

#include <optional>

class Pencereler;

class GezinmeCubugu : public QWidget
{
    Q_OBJECT

public:
    static constexpr int YUKSEKLIK = 22;  // mantıksal px

    explicit GezinmeCubugu(Pencereler *pencereler, QWidget *ebeveyn = nullptr);
    void katmanli(bool k) { katmanli_ = k; }

protected:
    bool event(QEvent *olay) override;
    void paintEvent(QPaintEvent *) override;
    void mousePressEvent(QMouseEvent *olay) override;
    void mouseMoveEvent(QMouseEvent *olay) override;
    void mouseReleaseEvent(QMouseEvent *olay) override;
    void leaveEvent(QEvent *olay) override;
    void showEvent(QShowEvent *olay) override;

private:
    void baslat(const QPointF &nokta, double zaman_ms);
    void tasi(const QPointF &nokta, double zaman_ms);
    void bitir(const QPointF &nokta, double zaman_ms);
    void sifirla_tutamac();
    void ana_ekrana_don();
    void izle(const QPointF &yol);
    void birak();
    void adim();
    void durum_satiri();

    Pencereler *pencereler_;
    std::optional<kabuk::hareket::Iz> iz_;
    kabuk::Yay yay_;
    kabuk::Deger x_, y_, uzama_;  // tutamacın kayması ve boyu
    QTimer zaman_;
    QElapsedTimer saat_;
    QElapsedTimer hareket_saati_;
    int dokunus_id_ = -1;
    bool katmanli_ = false;
    bool ilk_ = true;
};
