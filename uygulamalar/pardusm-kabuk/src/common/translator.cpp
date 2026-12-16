#include "translator.h"

#include <QCoreApplication>
#include <QFile>
#include <QLocale>
#include <QXmlStreamReader>

#include <cstdlib>

namespace shell::i18n {

namespace {

QString make_key(const QString &context, const QString &source)
{
    return context + QLatin1Char('\n') + source;
}

QString env_string(const char *name)
{
    const char *val = std::getenv(name);
    return val ? QString::fromUtf8(val) : QString();
}

}  // namespace

TsTranslator::TsTranslator(QObject *parent) : QTranslator(parent) {}

bool TsTranslator::load_ts(const QString &file_path)
{
    QFile file(file_path);
    if (!file.open(QIODevice::ReadOnly))
        return false;

    entries_.clear();
    QXmlStreamReader xml(&file);
    QString current_context;
    QString current_source;
    QString current_translation;
    bool in_message = false;
    bool skip_unfinished = false;

    while (!xml.atEnd()) {
        const auto token = xml.readNext();
        if (token == QXmlStreamReader::StartElement) {
            const auto tag = xml.name();
            if (tag == QLatin1String("context")) {
                current_context.clear();
            } else if (tag == QLatin1String("name") && !in_message) {
                current_context = xml.readElementText();
            } else if (tag == QLatin1String("message")) {
                in_message = true;
                current_source.clear();
                current_translation.clear();
                skip_unfinished = false;
            } else if (in_message && tag == QLatin1String("source")) {
                current_source = xml.readElementText();
            } else if (in_message && tag == QLatin1String("translation")) {
                const QString type = xml.attributes().value(QLatin1String("type")).toString();
                skip_unfinished = (type == QLatin1String("vanished") || type == QLatin1String("obsolete"));
                current_translation = xml.readElementText();
            }
        } else if (token == QXmlStreamReader::EndElement && xml.name() == QLatin1String("message")) {
            if (!skip_unfinished && !current_context.isEmpty() && !current_source.isEmpty()
                && !current_translation.isEmpty()) {
                entries_.insert(make_key(current_context, current_source), current_translation);
            }
            in_message = false;
        }
    }
    return !xml.hasError() && !entries_.isEmpty();
}

QString TsTranslator::translate(const char *context, const char *source_text, const char * /*disambiguation*/,
                                int /*n*/) const
{
    if (!context || !source_text)
        return {};
    return entries_.value(make_key(QString::fromUtf8(context), QString::fromUtf8(source_text)));
}

bool is_turkish_locale()
{
    QString loc = env_string("LC_ALL");
    if (loc.isEmpty())
        loc = env_string("LC_MESSAGES");
    if (loc.isEmpty())
        loc = env_string("LANG");
    if (loc.isEmpty())
        loc = QLocale::system().name();
    return loc.startsWith(QLatin1String("tr"), Qt::CaseInsensitive);
}

bool install_translator(QCoreApplication &app)
{
    if (!is_turkish_locale())
        return false;
    auto *translator = new TsTranslator(&app);
    if (!translator->load_ts(QStringLiteral(":/translations/pardusm_kabuk_tr.ts"))) {
        translator->deleteLater();
        return false;
    }
    return QCoreApplication::installTranslator(translator);
}

}  // namespace shell::i18n
