#include "Util.h"

#include <cstring>
#include <time.h>

#include <QDateTime>
#include <QFile>

unsigned int
Util::parseTime(const char* timeCStr)
{
    if (!timeCStr || !*timeCStr)
        return 0;

    QString s = QString::fromUtf8(timeCStr).trimmed();
    QDateTime dt = QDateTime::fromString(s, Qt::ISODateWithMs);
    if (!dt.isValid())
        dt = QDateTime::fromString(s, Qt::ISODate);
    if (dt.isValid()) {
        qint64 secs = dt.toSecsSinceEpoch();
        return (secs > 0) ? static_cast<unsigned int>(secs) : 0;
    }

    struct tm thisTime;
    std::memset(&thisTime, 0, sizeof(thisTime));
    if (strptime(timeCStr, "%Y-%m-%dT%H:%M:%SZ", &thisTime) != nullptr) {
        time_t t = timegm(&thisTime);
        return (t > 0) ? static_cast<unsigned int>(t) : 0;
    }
    return 0;
}

QString
Util::secondsToString(int seconds)
{
    int hours = seconds / 3600;
    int modhrs = int(seconds) % 3600;
    int mins = modhrs / 60;
    int secs = modhrs % 60;
    QChar zero('0');
    if (hours >= 1)
        return QString("%1hr%2m%3s").arg(hours)
                                    .arg(mins, 2, 10, zero)
                                    .arg(secs, 2, 10, zero);
    else
        return QString("%1m%2s").arg(mins, 2, 10, zero)
                                .arg(secs, 2, 10, zero);
}

void
Util::loadGLSLShader(QOpenGLShader::ShaderType type, const QString &file,
               QOpenGLShaderProgram *program)
{
    QByteArray source;
    QFile qrcFile(file);
    if (qrcFile.open(QIODevice::ReadOnly))
        source = qrcFile.readAll();
    if (source.size()) {
        if (!program->addShaderFromSourceCode(type, source)) {
            qWarning() << "Failed to compile shader '" << file << "':"
            << program->log();
        }
    } else {
        qWarning() << "Could not find GLSL resource: '" << file << "'";
    }
}
