/************************************************************************
 **
 **  Copyright (C) 2020-2026 Kevin B. Hendricks
 **
 **  This file is part of Sigil.
 **
 **  Sigil is free software: you can redistribute it and/or modify
 **  it under the terms of the GNU General Public License as published by
 **  the Free Software Foundation, either version 3 of the License, or
 **  (at your option) any later version.
 **
 **  Sigil is distributed in the hope that it will be useful,
 **  but WITHOUT ANY WARRANTY; without even the implied warranty of
 **  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 **  GNU General Public License for more details.
 **
 **  You should have received a copy of the GNU General Public License
 **  along with Sigil.  If not, see <http://www.gnu.org/licenses/>.
 **
 *************************************************************************/

#include <QFile>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QLocale>
#include <QRawFont>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QUrl>
#include <QVBoxLayout>
#include <QWebEngineProfile>
#include <QWebEngineView>

#include "FontPreview/FontPreviewHtml.h"
#include "FontPreview/FontPreviewSamples.h"
#include "Misc/Utility.h"
#include "ViewEditors/SimplePage.h"
#include "Widgets/FontView.h"

namespace {

QString CssWeight(int weight)
{
    if (weight < QFont::ExtraLight) return QStringLiteral("100");
    if (weight < QFont::Light) return QStringLiteral("200");
    if (weight < QFont::Normal) return QStringLiteral("300");
    if (weight < QFont::Medium) return QStringLiteral("400");
    if (weight < QFont::DemiBold) return QStringLiteral("500");
    if (weight < QFont::Bold) return QStringLiteral("600");
    if (weight < QFont::ExtraBold) return QStringLiteral("700");
    if (weight < QFont::Black) return QStringLiteral("800");
    return QStringLiteral("900");
}

QString WeightName(int weight)
{
    if (weight < QFont::ExtraLight) return QStringLiteral("Thin");
    if (weight < QFont::Light) return QStringLiteral("ExtraLight");
    if (weight < QFont::Normal) return QStringLiteral("Light");
    if (weight < QFont::Medium) return QStringLiteral("Normal");
    if (weight < QFont::DemiBold) return QStringLiteral("Medium");
    if (weight < QFont::Bold) return QStringLiteral("DemiBold");
    if (weight < QFont::ExtraBold) return QStringLiteral("Bold");
    if (weight < QFont::Black) return QStringLiteral("ExtraBold");
    return QStringLiteral("Black");
}

bool HasWeightInName(const QString &name, const QString &weightName)
{
    if (weightName.isEmpty()) {
        return true;
    }
    if (name.contains(weightName, Qt::CaseInsensitive)) {
        return true;
    }
    if (weightName == QLatin1String("DemiBold")) {
        return name.contains(QStringLiteral("SemiBold"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Semi Bold"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Demi Bold"), Qt::CaseInsensitive);
    }
    if (weightName == QLatin1String("Normal")) {
        return name.contains(QStringLiteral("Regular"), Qt::CaseInsensitive);
    }
    if (weightName == QLatin1String("ExtraLight")) {
        return name.contains(QStringLiteral("UltraLight"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Extra Light"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Ultra Light"), Qt::CaseInsensitive);
    }
    if (weightName == QLatin1String("ExtraBold")) {
        return name.contains(QStringLiteral("UltraBold"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Extra Bold"), Qt::CaseInsensitive)
            || name.contains(QStringLiteral("Ultra Bold"), Qt::CaseInsensitive);
    }
    if (weightName == QLatin1String("Black")) {
        return name.contains(QStringLiteral("Heavy"), Qt::CaseInsensitive);
    }
    return false;
}

}

FontView::FontView(QWidget *parent)
    : QWidget(parent),
      m_languageLabel(new QLabel(this)),
      m_language(new QComboBox(this)),
      m_coverage(new QLabel(this)),
      m_WebView(new QWebEngineView(this)),
      m_layout(new QVBoxLayout(this))
{
    m_languageLabel->setText(tr("Preview language"));
    m_language->addItem(tr("Auto: %1").arg(ProfileName(FontPreviewProfile::Generic)),
                        int(FontPreviewChoice::Auto));
    m_language->addItem(tr("Simplified Chinese"), int(FontPreviewChoice::SimplifiedChinese));
    m_language->addItem(tr("Traditional Chinese"), int(FontPreviewChoice::TraditionalChinese));
    m_language->addItem(tr("Chinese (Simplified/Traditional)"), int(FontPreviewChoice::ChineseMixed));
    m_language->addItem(tr("Japanese"), int(FontPreviewChoice::Japanese));
    m_language->addItem(tr("English"), int(FontPreviewChoice::English));
    m_language->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    m_language->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Fixed);
    m_coverage->setWordWrap(false);
    m_coverage->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_coverage->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);

    auto *toolbar = new QHBoxLayout();
    toolbar->setContentsMargins(0, 0, 0, 0);
    toolbar->addWidget(m_languageLabel);
    toolbar->addWidget(m_language);
    toolbar->addSpacing(16);
    toolbar->addWidget(m_coverage);
    toolbar->addStretch(1);

    m_WebView->setPage(new SimplePage(m_WebView));
    m_WebView->setContextMenuPolicy(Qt::NoContextMenu);
    m_WebView->setFocusPolicy(Qt::NoFocus);
    m_WebView->setAcceptDrops(false);
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    m_WebView->setUrl(QUrl(QStringLiteral("about:blank")));
#endif
    m_WebView->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
    m_layout->setContentsMargins(6, 4, 6, 4);
    m_layout->setSpacing(4);
    m_layout->addLayout(toolbar);
    m_layout->addWidget(m_WebView, 1);
    connect(m_language, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &FontView::LanguageChanged);
}

FontView::~FontView()
{
}

void FontView::ShowFont(const QString &path, const QStringList &bookLanguages)
{
    const bool bookChanged = bookLanguages != m_bookLanguages;
    m_path = path;
    m_bookLanguages = bookLanguages;
    if (bookChanged) {
        m_choice = FontPreviewChoice::Auto;
        const QSignalBlocker blocker(m_language);
        m_language->setCurrentIndex(0);
    }
    Rebuild();
}

void FontView::ReloadViewer()
{
    ShowFont(m_path, m_bookLanguages);
}

void FontView::LanguageChanged(int index)
{
    m_choice = FontPreviewChoice(m_language->itemData(index).toInt());
    Rebuild();
}

QString FontView::ProfileName(FontPreviewProfile profile) const
{
    switch (profile) {
        case FontPreviewProfile::SimplifiedChinese: return tr("Simplified Chinese");
        case FontPreviewProfile::TraditionalChinese: return tr("Traditional Chinese");
        case FontPreviewProfile::ChineseMixed: return tr("Chinese (Simplified/Traditional)");
        case FontPreviewProfile::Japanese: return tr("Japanese");
        case FontPreviewProfile::English: return tr("English");
        case FontPreviewProfile::Generic: return tr("Generic");
    }
    return tr("Generic");
}

void FontView::UpdateAutoLabel(FontPreviewProfile resolved)
{
    const QSignalBlocker blocker(m_language);
    m_language->setItemText(0, tr("Auto: %1").arg(ProfileName(resolved)));
    m_language->updateGeometry();
}

void FontView::Rebuild()
{
    if (m_path.isEmpty()) {
        return;
    }
    QFileInfo info(m_path);
    QByteArray fontBytes;
    {
        QFile fontFile(m_path);
        if (fontFile.open(QIODevice::ReadOnly)) {
            fontBytes = fontFile.readAll();
        }
    }
    QRawFont rawFont(m_path, 16.0);
    const FontPreviewProfile resolved = ResolveFontPreviewProfile(
        m_bookLanguages, m_choice, rawFont.supportedWritingSystems());
    UpdateAutoLabel(resolved);

    const FontPreviewSample &sample = FontPreviewSampleFor(resolved);
    const GlyphCoverageResult coverage = AnalyzeGlyphCoverage(rawFont, FontPreviewSpecimenText(sample));
    QString summary = FormatFontFileSize(info.size());
    const int glyphCount = CountFontGlyphs(fontBytes);
    if (glyphCount >= 0) {
        summary += QStringLiteral(" · ");
        summary += tr("%1 glyphs").arg(QLocale().toString(glyphCount));
    }
    summary += QStringLiteral("    ");
    if (coverage.total == 0) {
        summary += tr("Coverage: 0 / 0");
    } else {
        const double percent = 100.0 * coverage.supported / coverage.total;
        summary += tr("Coverage: %1 / %2 (%3%)")
                       .arg(coverage.supported)
                       .arg(coverage.total)
                       .arg(QString::number(percent, 'f', 1));
        summary += QStringLiteral("  ");
        if (coverage.missing.isEmpty()) {
            summary += tr("No missing glyphs");
        } else {
            summary += tr("Missing: %1").arg(coverage.missing.size());
        }
    }
    m_coverage->setText(summary);

    QString description = PreferredFontFamilyName(fontBytes, rawFont);
    const QString weightName = WeightName(rawFont.weight());
    if (!description.isEmpty() && !HasWeightInName(description, weightName)) {
        description += QLatin1Char(' ');
        description += weightName;
    }
    QString styleName = QStringLiteral("normal");
    if (rawFont.style() == QFont::StyleItalic) {
        styleName = QStringLiteral("italic");
        if (!description.isEmpty() && !description.contains(QStringLiteral("Italic"), Qt::CaseInsensitive)) {
            description += QStringLiteral(" Italic");
        }
    } else if (rawFont.style() == QFont::StyleOblique) {
        styleName = QStringLiteral("oblique");
        if (!description.isEmpty() && !description.contains(QStringLiteral("Oblique"), Qt::CaseInsensitive)) {
            description += QStringLiteral(" Oblique");
        }
    }
    if (description.isEmpty()) {
        description = tr("No reliable font data");
    }

    FontPreviewDocument document;
    document.fontUrl = QString::fromUtf8(QUrl::fromLocalFile(m_path).toEncoded());
    document.fontWeight = CssWeight(rawFont.weight());
    document.fontStyle = styleName;
    document.description = description;
    document.fileName = info.fileName();
    document.fileBytes = info.size();
    document.fileSizeText = FormatFontFileSize(info.size());
    if (glyphCount >= 0) {
        document.glyphSummary = tr("%1 glyphs").arg(QLocale().toString(glyphCount));
    }
    document.sample = sample;
    document.coverage = coverage;
    document.missingTooltip = tr("Not present in this font");
    document.omitFullyMissingLines = resolved == FontPreviewProfile::Generic;
    QString html = BuildFontPreviewHtml(document);
    if (Utility::IsDarkMode()) {
        html = Utility::AddDarkCSS(html);
    }
    m_WebView->page()->profile()->clearHttpCache();
    m_WebView->page()->setBackgroundColor(Utility::WebViewBackgroundColor());
    m_WebView->setHtml(html, QUrl::fromLocalFile(m_path));
}
