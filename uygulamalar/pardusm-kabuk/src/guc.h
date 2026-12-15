// Güç düğmesi: /dev/input/event* içinde KEY_POWER üreten aygıtları bulup dinler (oturum
// kullanıcısı "input" grubunda). logind'in güç düğmesini kapatma olarak işlemesi kilit
// ekranı sürecince engellenir (Inhibit "handle-power-key"); kısa basış = kilitle, uzun
// basış = kapat kararını kilit ekranı verir.
#pragma once

#include <QElapsedTimer>
#include <QObject>

#include <vector>

class QSocketNotifier;

class GucDugmesi : public QObject
{
    Q_OBJECT

public:
    explicit GucDugmesi(QObject *ebeveyn = nullptr);
    ~GucDugmesi() override;
    // Dinlenen aygıt sayısı (QEMU'da 0)
    int aygit_sayisi() const { return static_cast<int>(aygitlar_.size()); }

Q_SIGNALS:
    void basildi();
    // Bırakıldığında, basılı tutma süresiyle (ms)
    void birakildi(qint64 sure_ms);

private:
    struct Aygit {
        int fd = -1;
        QSocketNotifier *bildirici = nullptr;
        QElapsedTimer basili;
    };
    void oku(std::size_t sira);

    std::vector<Aygit> aygitlar_;
};
