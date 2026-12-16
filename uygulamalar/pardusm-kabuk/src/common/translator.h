// Lightweight Qt Linguist (.ts) XML translator loader (K5.04).
//
// Pardus offline chroot builds (scripts/build-apps-chroot.sh) omit qt6-l10n-tools
// (`lrelease`). Loading the embedded `.ts` catalog directly via QXmlStreamReader keeps
// the genuine `.ts` XML source format for translators while requiring zero extra
// build-time dependencies beyond Qt6::Core.
#pragma once

#include <QHash>
#include <QString>
#include <QTranslator>

class QCoreApplication;

namespace shell::i18n {

class TsTranslator final : public QTranslator
{
    Q_OBJECT

public:
    explicit TsTranslator(QObject *parent = nullptr);

    bool load_ts(const QString &file_path);
    bool isEmpty() const override { return entries_.isEmpty(); }
    QString translate(const char *context, const char *source_text, const char *disambiguation = nullptr,
                      int n = -1) const override;

private:
    QHash<QString, QString> entries_;
};

// Returns true when LC_ALL / LC_MESSAGES / LANG / Qt system locale prefers Turkish.
bool is_turkish_locale();

// Loads and installs the Turkish `.ts` translator on `app` when the active locale is Turkish.
bool install_translator(QCoreApplication &app);

}  // namespace shell::i18n
