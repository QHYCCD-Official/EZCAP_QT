#include "calibrationNaming.h"

#include <QDir>

QString g_lastCalibrationSavedPath;

namespace {

/* 文件名里不能出现的字符统一替换掉，避免相机型号带特殊字符时写盘失败 */
QString sanitizeNamePart(const QString &text)
{
    static const QString invalid = QStringLiteral("\\/:*?\"<>|");

    QString result = text.trimmed();
    for(int i = 0; i < result.size(); i++)
    {
        if(invalid.contains(result.at(i)) || result.at(i) == QLatin1Char(' '))
            result[i] = QLatin1Char('_');
    }

    return result.isEmpty() ? QStringLiteral("Unknown") : result;
}

/* 数字转成最短文本：1.0 -> "1"，0.050000 -> "0.05"，-10.0 -> "-10" */
QString numberText(double value, int precision)
{
    QString text = QString::number(value, 'f', precision);

    while(text.endsWith(QLatin1Char('0')))
        text.chop(1);

    if(text.endsWith(QLatin1Char('.')))
        text.chop(1);

    if(text == QLatin1String("-0"))
        text = QStringLiteral("0");

    return text.isEmpty() ? QStringLiteral("0") : text;
}

/*
 * 曝光时间按大小自动选单位，取 [1,1000) 区间的单位：
 *   1 s        -> "1s"
 *   0.05 s     -> "50ms"
 *   1200 s     -> "1200s"
 *   0.000001 s -> "1us"
 */
QString exposureTextWithUnit(double seconds)
{
    if(seconds <= 0.0)
        return QStringLiteral("0s");

    if(seconds >= 1.0)
        return numberText(seconds, 6) + QStringLiteral("s");

    const double milliSeconds = seconds * 1000.0;
    if(milliSeconds >= 1.0)
        return numberText(milliSeconds, 6) + QStringLiteral("ms");

    return numberText(seconds * 1000000.0, 3) + QStringLiteral("us");
}

} // namespace

QString calibrationImageFileName(const QString &directory,
                                 const QString &extension,
                                 const QString &cameraId,
                                 int binX, int binY,
                                 double exposureSeconds,
                                 int gain, int offset,
                                 int bits, int channels,
                                 int width, int height,
                                 int readMode,
                                 double temperatureC)
{
    const QString name = QStringLiteral("%1-BIN%2x%3-EXP%4-G%5-O%6-B%7-C%8-%9x%10-RM%11-T%12C%13")
            .arg(sanitizeNamePart(cameraId))
            .arg(binX)
            .arg(binY)
            .arg(exposureTextWithUnit(exposureSeconds))
            .arg(gain)
            .arg(offset)
            .arg(bits)
            .arg(channels)
            .arg(width)
            .arg(height)
            .arg(readMode)
            .arg(numberText(temperatureC, 1))
            .arg(extension);

    if(directory.isEmpty())
        return name;

    return QDir(directory).filePath(name);
}
