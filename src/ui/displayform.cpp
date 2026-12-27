/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

/**
 *  \file    displayform.cpp
 *  \brief   Fields of the page about the display, and their settings in the engine.
 *
 *  \author  Thomas Nemeth
 *  \date    2026-12-23
 */

#include "displayform.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>

// Values that the engine reads. Its RDP and VNC plugins define them, which the window cannot link to.

// "resolution", RDP
static constexpr int Size1280x720 = 0;      /*!< 1280 × 720 pixels.                                     */
static constexpr int Size1600x900 = 1;      /*!< 1600 × 900 pixels.                                     */
static constexpr int Size1920x1080 = 2;     /*!< 1920 × 1080 pixels.                                    */
static constexpr int FollowWindow = 3;      /*!< Size of the window, even when it changes, the default. */
static constexpr int SizeOfScreen = 4;      /*!< Size of the local screen.                              */
static constexpr int CustomSize = 5;        /*!< Size given by the "width" and "height" settings.       */
static constexpr int FirstSizeOfWindow = 7; /*!< Size of the window when connecting.                    */
static constexpr int DefaultWidth = 1920;   /*!< Custom width at first, in pixels.                      */
static constexpr int DefaultHeight = 1080;  /*!< Custom height at first, in pixels.                     */

// "windowedFit"
static constexpr int NoFit = 0;     /*!< The zoom does not follow the window, the default. */
static constexpr int FitWidth = 1;  /*!< The image fills the width of the window.          */
static constexpr int FitHeight = 2; /*!< The image fills the height of the window.         */

// "zoomFactor", in percent
static constexpr int DefaultZoom = 100; /*!< Actual size. */

// "colorDepth", RDP
static constexpr int RdpBestColors = 0; /*!< Best depth available, the default. */
static constexpr int Rdp24Bits = 2;     /*!< 24 bits per pixel.                 */
static constexpr int Rdp16Bits = 3;     /*!< 16 bits per pixel.                 */
static constexpr int Rdp8Bits = 4;      /*!< 8 bits per pixel.                  */

// "acceleration", RDP. The accelerated modes always use 32 bits.
static constexpr int BestAcceleration = 0; /*!< Best mode available, the default.              */
static constexpr int NoAcceleration = 3;   /*!< No acceleration, needed for less than 32 bits. */

// "desktopScaleFactor", RDP
static constexpr int ScaleOfScreen = 0;         /*!< Scale of the local screen, the default.    */
static constexpr int NoDesktopScale = 1;        /*!< Normal size.                               */
static constexpr int CustomDesktopScale = 2;    /*!< Scale given by "desktopScaleFactorCustom". */
static constexpr int DefaultDesktopScale = 100; /*!< Custom scale at first, in percent.         */

// "quality", VNC
static constexpr int HighQuality = 1;             /*!< No loss.                                 */
static constexpr int MediumQuality = 2;           /*!< The default.                             */
static constexpr int LowQuality = 3;              /*!< For slow connections.                    */
static constexpr int CustomQuality = 4;           /*!< Compression set by the user.             */
static constexpr int DefaultCompressionLevel = 5; /*!< Compression level at first, from 0 to 9. */
static constexpr int DefaultJpegQuality = 7;      /*!< JPEG quality at first, from 0 to 9.      */

// "colorDepth", VNC
static constexpr int VncColorsOfQuality = 0; /*!< Depth chosen from the quality, the default. */
static constexpr int Vnc24Bits = 1;          /*!< 24 bits per pixel.                          */
static constexpr int Vnc16Bits = 2;          /*!< 16 bits per pixel.                          */
static constexpr int Vnc8Bits = 3;           /*!< 8 bits per pixel.                           */


/**
 *  \brief Selects a value in a list, or the default one if the value is unknown.
 *
 * @param choice        list to change
 * @param value         value of the engine
 * @param defaultValue  value to select instead of an unknown one
 */
static void select(QComboBox *choice, int value, int defaultValue)
{
    const int index = choice->findData(value);
    choice->setCurrentIndex(index >= 0 ? index : choice->findData(defaultValue));
}


/**
 *  \brief Writes a number, unless the engine would use it anyway.
 *
 * @param group         settings of a machine
 * @param key           key of the setting
 * @param value         value to write
 * @param defaultValue  value that the engine uses without this setting
 */
static void saveUnlessDefault(KConfigGroup &group, const char *key, int value, int defaultValue)
{
    if (value != defaultValue) {
        group.writeEntry(key, value);
    }
}


DisplayForm::DisplayForm(QWidget *parent)
    : QWidget(parent)
{
    m_resolution = createChoice(QStringLiteral("resolution"));
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "Follow the size of the window"), FollowWindow);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "Size of the window when connecting"), FirstSizeOfWindow);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "Size of the screen of this computer"), SizeOfScreen);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "1280 × 720"), Size1280x720);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "1600 × 900"), Size1600x900);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "1920 × 1080"), Size1920x1080);
    m_resolution->addItem(i18nc("@item:inlistbox resolution", "Custom"), CustomSize);

    // The limits of the RDP protocol
    m_width = createNumber(QStringLiteral("width"), 200, 8192, i18nc("@label:spinbox accessible name", "Width in pixels"));
    m_height = createNumber(QStringLiteral("height"), 200, 8192, i18nc("@label:spinbox accessible name", "Height in pixels"));
    m_customSize = new QWidget(this);
    auto *sizeLayout = new QHBoxLayout(m_customSize);
    sizeLayout->setContentsMargins({});
    sizeLayout->addWidget(m_width);
    sizeLayout->addWidget(new QLabel(i18nc("@label between a width and a height", "×"), m_customSize));
    sizeLayout->addWidget(m_height);
    sizeLayout->addStretch();

    m_scale = new QCheckBox(i18nc("@option:check", "Scale the image to fit the window"), this);
    m_scale->setObjectName(QStringLiteral("scale"));
    m_scale->setToolTip(i18nc("@info:tooltip", "Otherwise, scroll bars appear when the remote desktop is larger than the window."));

    m_actualSize = createSizeChoice(QStringLiteral("actualSize"),
                                    i18nc("@option:radio size of the remote desktop", "Actual size"),
                                    i18nc("@info:tooltip", "Scroll bars appear when the remote desktop is larger than the window."));
    m_sessionZoom = createSizeChoice(QStringLiteral("sessionZoom"),
                                     QString(),
                                     i18nc("@info:tooltip", "Chosen with the zoom menu during a session. Any other choice here forgets it."));
    m_scaleImage = createSizeChoice(QStringLiteral("scaleImage"),
                                    i18nc("@option:radio size of the remote desktop", "Image scaled to the window"),
                                    i18nc("@info:tooltip", "The remote desktop keeps its size. Only its image is enlarged or reduced."));
    m_resizeDesktop = createSizeChoice(QStringLiteral("resizeDesktop"),
                                       i18nc("@option:radio size of the remote desktop", "Remote desktop resized to the window"),
                                       i18nc("@info:tooltip",
                                             "The size also changes for the other users of this desktop, and stays after the session. "
                                             "Some servers do not allow it: scroll bars then appear if needed."));
    m_actualSize->setChecked(true);

    m_quality = createChoice(QStringLiteral("quality"));
    m_quality->addItem(i18nc("@item:inlistbox quality", "High (lossless)"), HighQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Medium"), MediumQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Low (slow connection)"), LowQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Custom"), CustomQuality);

    const QString compressionLabel = i18nc("@label:slider", "Compression level:");
    m_compressionLevel = createLevel(QStringLiteral("compressionLevel"),
                                     DefaultCompressionLevel,
                                     compressionLabel,
                                     i18nc("@info:tooltip", "From 0 (none) to 9 (smallest data, but more work for both computers)."));
    m_jpeg = new QCheckBox(i18nc("@option:check", "Allow JPEG compression, which loses details"), this);
    m_jpeg->setObjectName(QStringLiteral("jpeg"));
    m_jpeg->setChecked(true);
    const QString jpegLabel = i18nc("@label:slider", "JPEG quality:");
    m_jpegQuality = createLevel(QStringLiteral("jpegQuality"),
                                DefaultJpegQuality,
                                jpegLabel,
                                i18nc("@info:tooltip", "From 0 (worst image) to 9 (best image)."));

    m_rdpColors = createChoice(QStringLiteral("rdpColors"));
    m_rdpColors->addItem(i18nc("@item:inlistbox colors", "Best available"), RdpBestColors);
    m_rdpColors->addItem(i18nc("@item:inlistbox colors", "24 bits, without acceleration"), Rdp24Bits);
    m_rdpColors->addItem(i18nc("@item:inlistbox colors", "16 bits, without acceleration"), Rdp16Bits);
    m_rdpColors->addItem(i18nc("@item:inlistbox colors", "8 bits, without acceleration"), Rdp8Bits);

    m_vncColors = createChoice(QStringLiteral("vncColors"));
    m_vncColors->addItem(i18nc("@item:inlistbox colors", "Depends on the quality"), VncColorsOfQuality);
    m_vncColors->addItem(i18nc("@item:inlistbox colors", "24 bits"), Vnc24Bits);
    m_vncColors->addItem(i18nc("@item:inlistbox colors", "16 bits"), Vnc16Bits);
    m_vncColors->addItem(i18nc("@item:inlistbox colors", "8 bits"), Vnc8Bits);

    m_desktopScale = createChoice(QStringLiteral("desktopScale"));
    m_desktopScale->addItem(i18nc("@item:inlistbox scale of the remote desktop", "Automatic"), ScaleOfScreen);
    m_desktopScale->addItem(i18nc("@item:inlistbox scale of the remote desktop", "Normal (100 %)"), NoDesktopScale);
    m_desktopScale->addItem(i18nc("@item:inlistbox scale of the remote desktop", "Custom"), CustomDesktopScale);
    m_desktopScale->setToolTip(i18nc("@info:tooltip", "Enlarges the texts and windows of the remote desktop. Automatic uses the scale set in Plasma for the screen of this computer. Some servers ignore it."));
    m_customDesktopScale =
        createNumber(QStringLiteral("customDesktopScale"), 100, 500, i18nc("@label:spinbox accessible name", "Scale of the remote desktop in percent"));
    m_customDesktopScale->setSuffix(i18nc("@item:valuesuffix percent", " %"));
    m_customDesktopScale->setSingleStep(25);
    m_desktopScaleRow = new QWidget(this);
    auto *scaleLayout = new QHBoxLayout(m_desktopScaleRow);
    scaleLayout->setContentsMargins({});
    scaleLayout->addWidget(m_desktopScale);
    scaleLayout->addWidget(m_customDesktopScale);

    m_layout = new QFormLayout(this);
    m_layout->setFieldGrowthPolicy(QFormLayout::ExpandingFieldsGrow);
    m_layout->addRow(i18nc("@label:listbox", "Resolution:"), m_resolution);
    m_layout->addRow(i18nc("@label:spinbox", "Custom size:"), m_customSize);
    m_layout->addRow(QString(), m_scale);
    m_layout->addRow(i18nc("@label size of the remote desktop", "Size:"), m_actualSize);
    m_layout->addRow(QString(), m_sessionZoom);
    m_layout->addRow(QString(), m_scaleImage);
    m_layout->addRow(QString(), m_resizeDesktop);
    m_layout->addRow(i18nc("@label:listbox", "Quality:"), m_quality);
    m_layout->addRow(compressionLabel, m_compressionLevel->parentWidget());
    m_layout->addRow(QString(), m_jpeg);
    m_layout->addRow(jpegLabel, m_jpegQuality->parentWidget());
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_rdpColors);
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_vncColors);
    m_layout->addRow(i18nc("@label:listbox", "Size of texts and windows:"), m_desktopScaleRow);

    m_width->setValue(DefaultWidth);
    m_height->setValue(DefaultHeight);
    m_scale->setChecked(true);
    select(m_quality, MediumQuality, MediumQuality);

    connect(m_quality, &QComboBox::currentIndexChanged, this, &DisplayForm::updateFields);
    connect(m_jpeg, &QCheckBox::toggled, this, &DisplayForm::updateFields);
    connect(m_resolution, &QComboBox::currentIndexChanged, this, &DisplayForm::updateFields);
    connect(m_desktopScale, &QComboBox::currentIndexChanged, this, &DisplayForm::updateFields);
    setProtocol(QStringLiteral("rdp"));
}


QComboBox *DisplayForm::createChoice(const QString &name)
{
    auto *choice = new QComboBox(this);
    choice->setObjectName(name);
    choice->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    return choice;
}


QSpinBox *DisplayForm::createNumber(const QString &name, int minimum, int maximum, const QString &label)
{
    auto *number = new QSpinBox(this);
    number->setObjectName(name);
    number->setRange(minimum, maximum);
    number->setAccessibleName(label);
    return number;
}


QRadioButton *DisplayForm::createSizeChoice(const QString &name, const QString &text, const QString &toolTip)
{
    auto *choice = new QRadioButton(text, this);
    choice->setObjectName(name);
    choice->setToolTip(toolTip);
    return choice;
}


QSlider *DisplayForm::createLevel(const QString &name, int value, const QString &label, const QString &toolTip)
{
    auto *row = new QWidget(this);
    row->setToolTip(toolTip);
    auto *slider = new QSlider(Qt::Horizontal, row);
    slider->setObjectName(name);
    slider->setAccessibleName(label);
    slider->setRange(0, 9);
    slider->setPageStep(1);
    slider->setValue(value);
    auto *number = new QLabel(QString::number(value), row);
    connect(slider, &QSlider::valueChanged, number, qOverload<int>(&QLabel::setNum));

    auto *layout = new QHBoxLayout(row);
    layout->setContentsMargins({});
    layout->addWidget(slider);
    layout->addWidget(number);
    return slider;
}


void DisplayForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    for (QWidget *field :
         {static_cast<QWidget *>(m_resolution), m_customSize, static_cast<QWidget *>(m_scale), static_cast<QWidget *>(m_rdpColors), m_desktopScaleRow}) {
        m_layout->setRowVisible(field, isRdp());
    }
    for (QWidget *field : {static_cast<QWidget *>(m_actualSize),
                           static_cast<QWidget *>(m_scaleImage),
                           static_cast<QWidget *>(m_resizeDesktop),
                           static_cast<QWidget *>(m_quality),
                           m_compressionLevel->parentWidget(),
                           static_cast<QWidget *>(m_jpeg),
                           m_jpegQuality->parentWidget(),
                           static_cast<QWidget *>(m_vncColors)}) {
        m_layout->setRowVisible(field, !isRdp());
    }
    m_layout->setRowVisible(m_sessionZoom, !isRdp() && m_sessionZoom->isChecked());
    updateFields();
}


void DisplayForm::loadZoom(const KConfigGroup &group)
{
    m_zoom = group.readEntry("zoomFactor", DefaultZoom);
    m_fit = group.readEntry("windowedFit", NoFit);
    switch (m_fit) {
    case FitWidth:
        m_sessionZoom->setText(i18nc("@option:radio size of the remote desktop", "Image fitted to the width of the window"));
        break;
    case FitHeight:
        m_sessionZoom->setText(i18nc("@option:radio size of the remote desktop", "Image fitted to the height of the window"));
        break;
    default:
        m_fit = NoFit;
        m_sessionZoom->setText(i18nc("@option:radio size of the remote desktop, %1 is a number", "Zoom of %1 %", m_zoom));
    }
}


void DisplayForm::saveZoom(KConfigGroup &group) const
{
    saveUnlessDefault(group, "zoomFactor", m_zoom, DefaultZoom);
    saveUnlessDefault(group, "windowedFit", m_fit, NoFit);
}


void DisplayForm::load(const KConfigGroup &group)
{
    loadZoom(group);
    if (isRdp()) {
        select(m_resolution, group.readEntry("resolution", FollowWindow), FollowWindow);
        m_width->setValue(group.readEntry("width", DefaultWidth));
        m_height->setValue(group.readEntry("height", DefaultHeight));
        m_scale->setChecked(group.readEntry("scaleToSize", true));
        select(m_rdpColors, group.readEntry("colorDepth", RdpBestColors), RdpBestColors);
        select(m_desktopScale, group.readEntry("desktopScaleFactor", ScaleOfScreen), ScaleOfScreen);
        m_customDesktopScale->setValue(group.readEntry("desktopScaleFactorCustom", DefaultDesktopScale));
    } else {
        // The file can have both. A desktop of the size of the window needs no scaling.
        if (group.readEntry("resizeDesktop", false)) {
            m_resizeDesktop->setChecked(true);
        } else if (group.readEntry("windowedScale", false)) {
            m_scaleImage->setChecked(true);
        } else if (m_zoom != DefaultZoom || m_fit != NoFit) {
            m_sessionZoom->setChecked(true);
        } else {
            m_actualSize->setChecked(true);
        }
        m_layout->setRowVisible(m_sessionZoom, m_sessionZoom->isChecked());
        select(m_quality, group.readEntry("quality", MediumQuality), MediumQuality);
        m_compressionLevel->setValue(group.readEntry("compressLevel", DefaultCompressionLevel));
        m_jpeg->setChecked(group.readEntry("enableJpeg", true));
        m_jpegQuality->setValue(group.readEntry("jpegQuality", DefaultJpegQuality));
        select(m_vncColors, group.readEntry("colorDepth", VncColorsOfQuality), VncColorsOfQuality);
    }
    updateFields();
}


void DisplayForm::save(KConfigGroup &group) const
{
    for (const char *key : {"resolution",
                            "width",
                            "height",
                            "scaleToSize",
                            "windowedScale",
                            "windowedFit",
                            "zoomFactor",
                            "resizeDesktop",
                            "colorDepth",
                            "acceleration",
                            "desktopScaleFactor",
                            "desktopScaleFactorCustom",
                            "quality",
                            "compressLevel",
                            "enableJpeg",
                            "jpegQuality"}) {
        group.deleteEntry(key);
    }

    if (!isRdp()) {
        if (m_resizeDesktop->isChecked()) {
            group.writeEntry("resizeDesktop", true);
        } else if (m_scaleImage->isChecked()) {
            group.writeEntry("windowedScale", true);
        } else if (m_sessionZoom->isChecked()) {
            saveZoom(group);
        }
        saveUnlessDefault(group, "quality", m_quality->currentData().toInt(), MediumQuality);
        if (isCustomQuality()) {
            saveUnlessDefault(group, "compressLevel", m_compressionLevel->value(), DefaultCompressionLevel);
            if (m_jpeg->isChecked()) {
                saveUnlessDefault(group, "jpegQuality", m_jpegQuality->value(), DefaultJpegQuality);
            } else {
                group.writeEntry("enableJpeg", false);
            }
        }
        saveUnlessDefault(group, "colorDepth", m_vncColors->currentData().toInt(), VncColorsOfQuality);
        return;
    }

    const int resolution = m_resolution->currentData().toInt();
    saveUnlessDefault(group, "resolution", resolution, FollowWindow);
    if (resolution == CustomSize) {
        group.writeEntry("width", m_width->value());
        group.writeEntry("height", m_height->value());
    }
    if (!m_scale->isChecked()) {
        group.writeEntry("scaleToSize", false);
        saveZoom(group);
    }
    const int colors = m_rdpColors->currentData().toInt();
    saveUnlessDefault(group, "colorDepth", colors, RdpBestColors);
    saveUnlessDefault(group, "acceleration", colors == RdpBestColors ? BestAcceleration : NoAcceleration, BestAcceleration);
    const int desktopScale = m_desktopScale->currentData().toInt();
    saveUnlessDefault(group, "desktopScaleFactor", desktopScale, ScaleOfScreen);
    if (desktopScale == CustomDesktopScale) {
        group.writeEntry("desktopScaleFactorCustom", m_customDesktopScale->value());
    }
}


FormSummary::Lines DisplayForm::summary() const
{
    using FormSummary::line;
    if (!isRdp()) {
        constexpr auto Detail = FormSummary::Level::Detail;
        const QRadioButton *size = m_actualSize;
        for (const QRadioButton *choice : {m_sessionZoom, m_scaleImage, m_resizeDesktop}) {
            if (choice->isChecked()) {
                size = choice;
            }
        }
        FormSummary::Lines lines{line(m_actualSize, size->text()), line(m_quality, m_quality->currentText())};
        if (isCustomQuality()) {
            lines.append(line(m_compressionLevel->parentWidget(), QString::number(m_compressionLevel->value()), Detail));
            lines.append(line(m_jpeg, Detail));
            if (m_jpeg->isChecked()) {
                lines.append(line(m_jpegQuality->parentWidget(), QString::number(m_jpegQuality->value()), Detail));
            }
        }
        lines.append(line(m_vncColors, m_vncColors->currentText()));
        return lines;
    }

    FormSummary::Lines lines{line(m_resolution, m_resolution->currentText())};
    if (m_resolution->currentData().toInt() == CustomSize) {
        const QString size = i18nc("@info %1 is a width and %2 a height, in pixels", "%1 × %2", m_width->text(), m_height->text());
        lines.append(line(m_customSize, size, FormSummary::Level::Detail));
    }
    lines.append(line(m_scale));
    lines.append(line(m_rdpColors, m_rdpColors->currentText()));
    const bool customScale = m_desktopScale->currentData().toInt() == CustomDesktopScale;
    lines.append(line(m_desktopScaleRow, customScale ? m_customDesktopScale->text() : m_desktopScale->currentText()));
    return lines;
}


bool DisplayForm::isRdp() const
{
    return m_protocol == QLatin1String("rdp");
}


bool DisplayForm::isCustomQuality() const
{
    return m_quality->currentData().toInt() == CustomQuality;
}


void DisplayForm::updateFields()
{
    m_customSize->setEnabled(m_resolution->currentData().toInt() == CustomSize);
    m_customDesktopScale->setEnabled(m_desktopScale->currentData().toInt() == CustomDesktopScale);
    m_compressionLevel->parentWidget()->setEnabled(isCustomQuality());
    m_jpeg->setEnabled(isCustomQuality());
    m_jpegQuality->parentWidget()->setEnabled(isCustomQuality() && m_jpeg->isChecked());
}

