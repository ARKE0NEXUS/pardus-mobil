// Ana ekran: saat, tarih, uygulama araması ve uygulama ızgarası.
#pragma once

#include "yay.h"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QPixmap>
#include <QTimer>
#include <QWidget>

#include <cstdint>
#include <vector>

class QAction;
class QGridLayout;
class QLabel;
class QLineEdit;
class QScrollArea;
class QVBoxLayout;
class Pencereler;
class SimgeDugmesi;

// Uygulama açılırken simgeden tam ekrana büyüyen, uygulamanın renginde geçiş.
// Uygulama penceresi gelince onun altında kalır; sonra kendiliğinden söner.
class AcilisKatmani : public QWidget
{
public:
    explicit AcilisKatmani(QWidget *ebeveyn);
    void baslat(const QRectF &kaynak, const QColor &renk, const QPixmap &yuz);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    void adim();

    QRectF kaynak_;
    QColor renk_;
    QPixmap yuz_;
    kabuk::Yay yay_{300.0, 0.9};
    kabuk::Yay sonme_{120.0, 1.0};
    kabuk::Deger ilerleme_;
    kabuk::Deger saydamlik_;
    bool sonuyor_ = false;
    QTimer zaman_, bekle_;
    QElapsedTimer saat_;
};

class AnaEkran : public QWidget
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "tr.org.pardus.mobil.Kabuk")

public:
    explicit AnaEkran(Pencereler *pencereler, QWidget *ebeveyn = nullptr);
    // Layer-shell kullanılıyor mu (yalnızca durum satırı ve ekran uyarlaması için)
    void katmanli(bool k) { katmanli_ = k; }

public Q_SLOTS:
    // Gezinme çubuğu (ayrı süreç) phoc gibi set_minimized'ı yok sayan compositor'lerde
    // ana ekranı üst katmana çıkarıp uygulama açılınca geri indirir
    Q_SCRIPTABLE void AnaEkranaDon();
    Q_SCRIPTABLE void UygulamayaDon();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;
    void showEvent(QShowEvent *) override;
    void keyPressEvent(QKeyEvent *) override;
    bool eventFilter(QObject *nesne, QEvent *olay) override;

private:
    void yukle(bool canlandir);
    void yerlestir();
    void saati_yaz();
    void ac(SimgeDugmesi *s);
    void ac_kimlikle(const char *parca);
    void bildir(const QString &metin);
    void durum_satiri();
    void uyarla();
    void katmani_guncelle();

    Pencereler *pencereler_ = nullptr;
    QVBoxLayout *dikey_ = nullptr;
    QLabel *saat_ = nullptr;
    QLabel *tarih_ = nullptr;
    QLineEdit *arama_ = nullptr;
    QAction *temizle_ = nullptr;
    QScrollArea *kaydirma_ = nullptr;
    QWidget *izgara_ = nullptr;
    QGridLayout *duzen_ = nullptr;
    QLabel *bos_ = nullptr;
    QLabel *bildirim_ = nullptr;
    AcilisKatmani *acilis_ = nullptr;
    std::vector<SimgeDugmesi *> simgeler_;
    std::vector<std::uint32_t> bilinen_pencereler_;
    QPixmap zemin_;
    QFileSystemWatcher izleyici_;
    QTimer yenile_, saat_zamani_, bildirim_zamani_;
    bool katmanli_ = false;
    bool ustte_ = false;
    bool ilk_gosterim_ = true;
    // Uyarlanır düzen: telefon / tablet / akıllı tahta
    double olcek_ = 1.0;
    int sutun_ = 4;
};
