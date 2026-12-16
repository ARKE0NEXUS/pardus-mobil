// Hardware power key listener scanning /dev/input/event* for KEY_POWER devices.
// LockScreen inhibits systemd-logind handle-power-key so short presses lock and long presses power off.
#pragma once

#include <QElapsedTimer>
#include <QObject>

#include <vector>

class QSocketNotifier;

class PowerKeyListener : public QObject
{
    Q_OBJECT

public:
    explicit PowerKeyListener(QObject *parent = nullptr);
    ~PowerKeyListener() override;

    int device_count() const { return static_cast<int>(devices_.size()); }

Q_SIGNALS:
    void pressed();
    void released(qint64 duration_ms);

private:
    struct InputDevice {
        int fd = -1;
        QSocketNotifier *notifier = nullptr;
        QElapsedTimer held_timer;
    };

    void read_device(std::size_t index);

    std::vector<InputDevice> devices_;
};
