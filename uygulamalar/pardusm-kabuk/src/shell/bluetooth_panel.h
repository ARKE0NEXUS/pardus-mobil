// Quick settings Bluetooth page (MS1.06, SY4.07, K2.03): power, scan, paired and
// nearby devices, pair / connect / disconnect / forget, and pairing code prompts.
// All work is delegated to BluetoothManager; the page only renders its state.
#pragma once

#include <QWidget>

class BluetoothManager;
class QFrame;
class QLabel;
class QLineEdit;
class QPushButton;
class QVBoxLayout;

class BluetoothPanel : public QWidget
{
    Q_OBJECT

public:
    BluetoothPanel(BluetoothManager *manager, QWidget *parent = nullptr);

    QString status_text() const;
    bool prompt_visible() const;

Q_SIGNALS:
    void back_requested();
    // Raised when the remote side starts pairing and the user must answer.
    void attention_requested();

public Q_SLOTS:
    void refresh();

protected:
    void showEvent(QShowEvent *ev) override;
    void hideEvent(QHideEvent *ev) override;

private:
    void rebuild_devices();
    void show_prompt(const QString &title, const QString &code, bool needs_answer, bool pin_entry = false,
                     bool numeric_only = false);
    void hide_prompt();
    QWidget *make_row(const QString &path);
    QLabel *make_section(const QString &text);

    BluetoothManager *manager_;
    QPushButton *power_btn_ = nullptr;
    QPushButton *scan_btn_ = nullptr;
    QLabel *status_lbl_ = nullptr;
    QFrame *prompt_ = nullptr;
    QLabel *prompt_title_ = nullptr;
    QLabel *prompt_code_ = nullptr;
    QLineEdit *prompt_pin_edit_ = nullptr;
    QPushButton *prompt_accept_ = nullptr;
    QPushButton *prompt_reject_ = nullptr;
    QWidget *list_container_ = nullptr;
    QVBoxLayout *list_layout_ = nullptr;
    QString last_error_;
    bool pin_mode_ = false;
};
