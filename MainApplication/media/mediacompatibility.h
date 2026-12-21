#ifndef MEDIACOMPATIBILITY_H
#define MEDIACOMPATIBILITY_H

#include <QRegularExpression>
#include <QString>

namespace MediaFilenameCompatibility
{
inline bool isDeviceDisplayCompatiblePath(const QString &path)
{
    // EgoGIG's oem2wh1602d_cyr table preserves printable ASCII bytes 0x20 through 0x7E.
    static const QRegularExpression printableAsciiRegex(QStringLiteral("^[\\x20-\\x7E]+$"));
    return printableAsciiRegex.match(path).hasMatch();
}

inline bool isFatFsCompatibleComponent(const QString &component)
{
    if (component.isEmpty() || component == QStringLiteral(".") || component == QStringLiteral("..")
        || component.size() > 255 || component.endsWith(QLatin1Char('.')) || component.endsWith(QLatin1Char(' ')))
    {
        return false;
    }

    static const QString cp866Extended = QStringLiteral("АБВГДЕЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ"
                                                        "абвгдежзийклмнопрстуфхцчшщъыьэюя"
                                                        "ЁёЄєЇїЎў°∙·√№¤■ "
                                                        "░▒▓│┤╡╢╖╕╣║╗╝╜╛┐└┴┬├─┼╞╟╚╔╩╦╠═╬╧╨╤╥╙╘╒╓╫╪┘┌█▄▌▐▀");
    static const QString forbidden = QStringLiteral("\"*/:<>?\\|");

    for (const QChar character : component)
    {
        const ushort codePoint = character.unicode();
        if (codePoint < 0x20 || codePoint == 0x7f || forbidden.contains(character))
            return false;

        const bool ascii = codePoint >= 0x20 && codePoint <= 0x7e;
        if (!ascii && !cp866Extended.contains(character))
            return false;
    }

    return true;
}
} // namespace MediaFilenameCompatibility

#endif // MEDIACOMPATIBILITY_H
