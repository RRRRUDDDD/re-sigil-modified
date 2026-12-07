#include <cstdlib>
#include <iostream>

#include <QFileInfo>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QPair>
#include <QRawFont>
#include <QtEndian>

#include "FontPreview/FontGlyphCoverage.h"
#include "FontPreview/FontPreviewHtml.h"
#include "FontPreview/FontPreviewLanguage.h"
#include "FontPreview/FontPreviewSamples.h"

namespace {

void Require(bool condition, const char *message)
{
    if (!condition) {
        std::cerr << message << '\n';
        std::exit(EXIT_FAILURE);
    }
}

void ExpectProfile(const QString &tag, FontPreviewProfile profile, const char *message)
{
    const FontPreviewProfile resolved = ResolveFontPreviewProfile(
        tag.isNull() ? QStringList() : QStringList{tag},
        FontPreviewChoice::Auto,
        {});
    Require(resolved == profile, message);
}

void AppendBig16(QByteArray &out, quint16 value)
{
    uchar buf[2];
    qToBigEndian<quint16>(value, buf);
    out.append(reinterpret_cast<const char *>(buf), 2);
}

void AppendBig32(QByteArray &out, quint32 value)
{
    uchar buf[4];
    qToBigEndian<quint32>(value, buf);
    out.append(reinterpret_cast<const char *>(buf), 4);
}

QByteArray EncodeUtf16Be(const QString &text)
{
    QByteArray out;
    out.reserve(text.size() * 2);
    for (int i = 0; i < text.size(); ++i) {
        AppendBig16(out, text.at(i).unicode());
    }
    return out;
}

struct NameRecordSpec {
    quint16 platform;
    quint16 encoding;
    quint16 language;
    quint16 nameId;
    QByteArray bytes;
};

QByteArray BuildNameTable(const QList<NameRecordSpec> &records)
{
    QByteArray table;
    AppendBig16(table, 0);
    AppendBig16(table, quint16(records.size()));
    const quint16 storageOffset = quint16(6 + records.size() * 12);
    AppendBig16(table, storageOffset);
    QByteArray strings;
    for (int i = 0; i < records.size(); ++i) {
        const NameRecordSpec &rec = records.at(i);
        AppendBig16(table, rec.platform);
        AppendBig16(table, rec.encoding);
        AppendBig16(table, rec.language);
        AppendBig16(table, rec.nameId);
        AppendBig16(table, quint16(rec.bytes.size()));
        AppendBig16(table, quint16(strings.size()));
        strings.append(rec.bytes);
    }
    table.append(strings);
    return table;
}

QByteArray BuildSfnt(const QList<QPair<quint32, QByteArray>> &tables)
{
    QByteArray sfnt;
    AppendBig32(sfnt, 0x00010000u);
    AppendBig16(sfnt, quint16(tables.size()));
    AppendBig16(sfnt, 0);
    AppendBig16(sfnt, 0);
    AppendBig16(sfnt, 0);
    quint32 offset = quint32(12 + tables.size() * 16);
    QByteArray body;
    for (int i = 0; i < tables.size(); ++i) {
        const quint32 tag = tables.at(i).first;
        const QByteArray &data = tables.at(i).second;
        AppendBig32(sfnt, tag);
        AppendBig32(sfnt, 0);
        AppendBig32(sfnt, offset);
        AppendBig32(sfnt, quint32(data.size()));
        body.append(data);
        offset += quint32(data.size());
    }
    sfnt.append(body);
    return sfnt;
}

QByteArray BuildWoff(const QList<QPair<quint32, QByteArray>> &tables)
{
    QByteArray woff;
    woff.append("wOFF", 4);
    AppendBig32(woff, 0x00010000u);
    AppendBig32(woff, 0);
    AppendBig16(woff, quint16(tables.size()));
    AppendBig16(woff, 0);
    for (int i = 0; i < 7; ++i) {
        AppendBig32(woff, 0);
    }
    quint32 offset = quint32(44 + tables.size() * 20);
    QByteArray body;
    for (int i = 0; i < tables.size(); ++i) {
        const quint32 tag = tables.at(i).first;
        const QByteArray &orig = tables.at(i).second;
        const QByteArray compressed = qCompress(orig).mid(4);
        const bool useCompressed = compressed.size() < orig.size();
        const QByteArray &payload = useCompressed ? compressed : orig;
        AppendBig32(woff, tag);
        AppendBig32(woff, offset);
        AppendBig32(woff, quint32(payload.size()));
        AppendBig32(woff, quint32(orig.size()));
        AppendBig32(woff, 0);
        body.append(payload);
        offset += quint32(payload.size());
    }
    woff.append(body);
    return woff;
}

}

int main(int argc, char **argv)
{
    QGuiApplication app(argc, argv);

    ExpectProfile(QStringLiteral("zh-CN"), FontPreviewProfile::SimplifiedChinese, "zh-CN");
    ExpectProfile(QStringLiteral("zh-cn"), FontPreviewProfile::SimplifiedChinese, "zh-cn");
    ExpectProfile(QStringLiteral("ZH_CN"), FontPreviewProfile::SimplifiedChinese, "ZH_CN");
    ExpectProfile(QStringLiteral("zh-SG"), FontPreviewProfile::SimplifiedChinese, "zh-SG");
    ExpectProfile(QStringLiteral("zh-Hans"), FontPreviewProfile::SimplifiedChinese, "zh-Hans");
    ExpectProfile(QStringLiteral("zh-Hans-CN"), FontPreviewProfile::SimplifiedChinese, "zh-Hans-CN");
    ExpectProfile(QStringLiteral("zh-TW"), FontPreviewProfile::TraditionalChinese, "zh-TW");
    ExpectProfile(QStringLiteral("zh-HK"), FontPreviewProfile::TraditionalChinese, "zh-HK");
    ExpectProfile(QStringLiteral("zh-Hant"), FontPreviewProfile::TraditionalChinese, "zh-Hant");
    ExpectProfile(QStringLiteral("zh-Hant-HK"), FontPreviewProfile::TraditionalChinese, "zh-Hant-HK");
    ExpectProfile(QStringLiteral("zh"), FontPreviewProfile::ChineseMixed, "bare zh");
    ExpectProfile(QStringLiteral("ja"), FontPreviewProfile::Japanese, "ja");
    ExpectProfile(QStringLiteral("ja-JP"), FontPreviewProfile::Japanese, "ja-JP");
    ExpectProfile(QStringLiteral("en"), FontPreviewProfile::English, "en");
    ExpectProfile(QStringLiteral("en-US"), FontPreviewProfile::English, "en-US");
    ExpectProfile(QStringLiteral("en-GB"), FontPreviewProfile::English, "en-GB");

    const FontPreviewProfile und = ResolveFontPreviewProfile(
        {QStringLiteral("und")}, FontPreviewChoice::Auto, {QFontDatabase::Latin});
    Require(und == FontPreviewProfile::English, "und with a Latin font falls back to English");
    const FontPreviewProfile empty = ResolveFontPreviewProfile(
        {}, FontPreviewChoice::Auto, {QFontDatabase::Japanese, QFontDatabase::Latin});
    Require(empty == FontPreviewProfile::Japanese, "one CJK writing system wins over Latin");
    const FontPreviewProfile pan = ResolveFontPreviewProfile(
        {}, FontPreviewChoice::Auto,
        {QFontDatabase::SimplifiedChinese, QFontDatabase::TraditionalChinese, QFontDatabase::Japanese});
    Require(pan == FontPreviewProfile::Generic, "several CJK systems use the generic sample");
    const FontPreviewProfile manual = ResolveFontPreviewProfile(
        {QStringLiteral("zh-CN")}, FontPreviewChoice::Japanese, {QFontDatabase::Latin});
    Require(manual == FontPreviewProfile::Japanese, "manual choice overrides the book language");

    const FontPreviewSample &simplified = FontPreviewSampleFor(FontPreviewProfile::SimplifiedChinese);
    const FontPreviewSample &traditional = FontPreviewSampleFor(FontPreviewProfile::TraditionalChinese);
    const FontPreviewSample &japanese = FontPreviewSampleFor(FontPreviewProfile::Japanese);
    const FontPreviewSample &english = FontPreviewSampleFor(FontPreviewProfile::English);
    const QString simplifiedText = FontPreviewSpecimenText(simplified);
    const QString traditionalText = FontPreviewSpecimenText(traditional);
    const QString japaneseText = FontPreviewSpecimenText(japanese);
    const QString englishText = FontPreviewSpecimenText(english);
    Require(simplifiedText.contains(QStringLiteral("吃人")) && simplifiedText.contains(QStringLiteral("孔乙己"))
                && simplifiedText.contains(QStringLiteral("云雀")) && simplifiedText.contains(QStringLiteral("学而时习之")),
            "simplified sample must keep several original passages");
    Require(!simplifiedText.contains(QStringLiteral("滿紙荒唐言")),
            "simplified sample must not reuse the traditional poem");
    Require(traditionalText.contains(QStringLiteral("都云作者痴"))
                && !traditionalText.contains(QStringLiteral("都雲作者痴"))
                && traditionalText.contains(QStringLiteral("花謝花飛"))
                && traditionalText.contains(QStringLiteral("我與父親"))
                && traditionalText.contains(QStringLiteral("關關雎鳩")),
            "traditional sample must keep original characters, including 云 not 雲");
    Require(!traditionalText.contains(QStringLiteral("吃人")),
            "traditional sample must not copy the simplified story");
    Require(japaneseText.contains(QStringLiteral("吾輩は猫である"))
                && japaneseText.contains(QStringLiteral("ニャー"))
                && japaneseText.contains(QStringLiteral("イギリス"))
                && japaneseText.contains(QStringLiteral("やうやう"))
                && japaneseText.contains(QStringLiteral("がぎぐげご"))
                && japaneseText.contains(QStringLiteral("パピプペポ")),
            "Japanese sample must include prose, katakana, historical kana, and the kana charts");
    Require(englishText.contains(QStringLiteral("truth universally acknowledged"))
                && englishText.contains(QStringLiteral("Jabberwock"))
                && englishText.contains(QStringLiteral("explicit"))
                && englishText.contains(QStringLiteral("lazy dog"))
                && englishText.contains(QStringLiteral("question")),
            "English sample must keep the literary lines and the pangram");
    Require(!englishText.contains(QStringLiteral("汉字排版")),
            "samples must not keep the composed typography sentence");

    const QString marked = MarkMissingGlyphs(QStringLiteral("A&B<"), {uint('A')},
                                             QStringLiteral("Not present \"here\""));
    Require(marked.contains(QStringLiteral("missing-glyph")) && marked.contains(QStringLiteral("&amp;"))
                && marked.contains(QStringLiteral("&lt;")) && marked.contains(QStringLiteral("&quot;")),
            "missing glyphs must be marked without breaking HTML");
    Require(!marked.mid(marked.indexOf(QStringLiteral(">")) + 1, 1).contains(QLatin1Char('A'))
                || marked.contains(QStringLiteral(">A</span>")),
            "the missing letter itself must remain visible");

    const QFont uiFont = QFontDatabase::systemFont(QFontDatabase::GeneralFont);
    const QRawFont raw = QRawFont::fromFont(uiFont);
    Require(raw.isValid(), "the system UI font must load");
    const GlyphCoverageResult coverage = AnalyzeGlyphCoverage(raw, QStringLiteral("A  A\n\uE000"));
    Require(coverage.total == 2, "spaces are ignored and repeated letters count once");
    Require(coverage.missing.contains(uint('A')) == !raw.supportsCharacter(uint('A')),
            "coverage must agree with supportsCharacter");
    if (!raw.supportsCharacter(0xE000)) {
        Require(coverage.missing.contains(0xE000), "a private-use character absent from the font is missing");
    }

    Require(FormatFontFileSize(0) == QStringLiteral("0 B"), "zero bytes stay in bytes");
    Require(FormatFontFileSize(512) == QStringLiteral("512 B"), "small files stay in bytes");
    Require(FormatFontFileSize(1024) == QStringLiteral("1 KB"), "1024 bytes is 1 KB");
    Require(FormatFontFileSize(77428) == QStringLiteral("75.61 KB"), "mid-size fonts use KB");
    Require(FormatFontFileSize(13099364) == QStringLiteral("12.49 MB"), "large fonts use MB");
    QByteArray tinyFont(28 + 6, '\0');
    tinyFont[1] = 1;
    tinyFont[5] = 1;
    tinyFont[12] = 'm';
    tinyFont[13] = 'a';
    tinyFont[14] = 'x';
    tinyFont[15] = 'p';
    tinyFont[23] = 28;
    tinyFont[33] = 37;
    Require(CountFontGlyphs(tinyFont) == 37, "maxp glyph count must be read");

    const QByteArray familySfnt = BuildSfnt({
        {0x6e616d65u, BuildNameTable({
            {3, 1, 0x0804, 1, EncodeUtf16Be(QStringLiteral("测试黑体"))},
            {3, 1, 0x0409, 1, EncodeUtf16Be(QStringLiteral("YW HeiTi SemiBold"))}
        })}
    });
    Require(PreferredFontFamilyName(familySfnt) == QStringLiteral("YW HeiTi SemiBold"),
            "raw SFNT name table must read true family name and prefer en-US");

    const QByteArray typoSfnt = BuildSfnt({
        {0x6e616d65u, BuildNameTable({
            {3, 1, 0x0409, 1, EncodeUtf16Be(QStringLiteral("Source Han Sans Medium"))},
            {3, 1, 0x0409, 16, EncodeUtf16Be(QStringLiteral("Source Han Sans"))}
        })}
    });
    Require(PreferredFontFamilyName(typoSfnt) == QStringLiteral("Source Han Sans"),
            "typographic family (nameID 16) must win over legacy family (nameID 1)");

    const QByteArray cjkOnlySfnt = BuildSfnt({
        {0x6e616d65u, BuildNameTable({
            {3, 1, 0x0804, 1, EncodeUtf16Be(QStringLiteral("方正雅宋"))}
        })}
    });
    Require(PreferredFontFamilyName(cjkOnlySfnt) == QStringLiteral("方正雅宋"),
            "non-English Unicode family name must still be used when no en-US entry exists");

    const QByteArray macOnlySfnt = BuildSfnt({
        {0x6e616d65u, BuildNameTable({
            {1, 0, 0, 1, QByteArray("ClassicMacFont")}
        })}
    });
    Require(PreferredFontFamilyName(macOnlySfnt) == QStringLiteral("ClassicMacFont"),
            "Mac Roman family name must be used as fallback when no Unicode record exists");

    QByteArray maxpTable(6, '\0');
    maxpTable[5] = 42;
    const QByteArray woffFont = BuildWoff({
        {0x6d617870u, maxpTable},
        {0x6e616d65u, BuildNameTable({
            {3, 1, 0x0409, 1, EncodeUtf16Be(QStringLiteral("Woff Preview Sans"))}
        })}
    });
    Require(CountFontGlyphs(woffFont) == 42, "WOFF maxp glyph count must be read");
    Require(PreferredFontFamilyName(woffFont) == QStringLiteral("Woff Preview Sans"),
            "WOFF name table family must be read");

    FontPreviewDocument document;
    document.fontUrl = QStringLiteral("font.ttf");
    document.fontWeight = QStringLiteral("400");
    document.fontStyle = QStringLiteral("normal");
    document.description = QStringLiteral("Test");
    document.fileName = QStringLiteral("Test.ttf");
    document.fileBytes = 2048;
    document.glyphSummary = QStringLiteral("120 glyphs");
    document.sample = FontPreviewSampleFor(FontPreviewProfile::Generic);
    document.omitFullyMissingLines = true;
    document.coverage = AnalyzeGlyphCoverage(raw, FontPreviewSpecimenText(document.sample));
    const QString html = BuildFontPreviewHtml(document);
    Require(html.contains(QStringLiteral("SigilPreviewFace")) && html.contains(QStringLiteral("Aa Bb Cc")),
            "generic preview must keep the Latin line");
    Require(html.contains(QStringLiteral("Test.ttf · 2 KB · 120 glyphs")),
            "preview must show a scaled file size and the glyph count");
    Require(html.contains(QStringLiteral("class=\"font-title\"")) && !html.contains(QStringLiteral("opacity: 0.75")),
            "preview title must use dedicated heading class without faded opacity");
    Require(html.contains(QStringLiteral("font-size:40px;")) && html.contains(QStringLiteral("font-size:20px;")),
            "preview must use enlarged default specimen sizes");
    if (!raw.supportsCharacter(QStringLiteral("汉").at(0).unicode())) {
        Require(!html.contains(QStringLiteral("汉")),
                "a Latin font must not present fallback Chinese as if the font contained it");
    }

    return EXIT_SUCCESS;
}
