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

#include "zoommenu.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QRadioButton>
#include <QScreen>
#include <QSlider>
#include <QSpinBox>

#include <utility>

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

// Choices of zoom. The first ones are the values of "windowedFit", the others have their own settings.
static constexpr int FixedZoom = 0;     /*!< The zoom does not follow the window, the default of VNC.  */
static constexpr int FitWidth = 1;      /*!< The image fills the width of the window.                  */
static constexpr int FitHeight = 2;     /*!< The image fills the height of the window.                 */
static constexpr int FitWindow = 3;     /*!< The whole image is visible, the default of RDP.           */
static constexpr int ResizeDesktop = 4; /*!< The desktop follows the window, only for VNC.             */
static constexpr int FitDesktop = 5;    /*!< Fixed zoom too, but the window has the size of the image. */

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


/**
 *  \brief Reads the choice of zoom.
 *
 *      The file can have several of them: the order is the one of the session.
 *
 * @param isRdp  whether the protocol is RDP, otherwise it is VNC
 * @param group  settings of a machine
 * @return       the choice
 */
static int zoomChoice(bool isRdp, const KConfigGroup &group)
{
    // A desktop of the size of the window needs no scaling
    if (!isRdp && group.readEntry("resizeDesktop", false)) {
        return ResizeDesktop;
    }
    if (isRdp ? group.readEntry("scaleToSize", true) : group.readEntry("windowedScale", false)) {
        return FitWindow;
    }
    const int fit = group.readEntry("windowedFit", FixedZoom);
    if (fit == FitWidth || fit == FitHeight) {
        return fit;
    }
    return group.readEntry("windowFitsDesktop", false) ? FitDesktop : FixedZoom;
}


/**
 *  \brief Tells whether a choice of zoom uses the percentage.
 *
 * @param choice  choice of zoom
 * @return        whether the zoom is fixed
 */
static bool hasPercent(int choice)
{
    return choice == FixedZoom || choice == FitDesktop;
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

    m_zoom = new QButtonGroup(this);
    m_zoom->setObjectName(QStringLiteral("zoom"));
    m_zoomRow = new QWidget(this);
    auto *zoomLayout = new QGridLayout(m_zoomRow);
    zoomLayout->setContentsMargins(0, 0, 0, fontMetrics().height() / 2); // Apart from the next field
    zoomLayout->setVerticalSpacing(0); // The buttons are already as high as the fields
    zoomLayout->setColumnStretch(1, 1);
    m_zoomPercent = createPercent(QStringLiteral("zoomPercent"));
    m_fittedZoomPercent = createPercent(QStringLiteral("fittedZoomPercent"));
    connect(m_zoomPercent, &QSpinBox::valueChanged, m_fittedZoomPercent, &QSpinBox::setValue);
    connect(m_fittedZoomPercent, &QSpinBox::valueChanged, m_zoomPercent, &QSpinBox::setValue);
    const QString scrollBars = i18nc("@info:tooltip", "Scroll bars appear when the remote desktop is larger than the window.");
    const QString onlyImage = i18nc("@info:tooltip", "The remote desktop keeps its size. Only its image is enlarged or reduced.");
    addZoom(i18nc("@option:radio zoom", "Window fitted to the remote desktop"), FitDesktop, m_fittedZoomPercent);
    addZoom(i18nc("@option:radio zoom", "Image scaled to the window"), FitWindow)->setToolTip(onlyImage);
    addZoom(i18nc("@option:radio zoom", "Image fitted to the width of the window"), FitWidth)->setToolTip(onlyImage);
    addZoom(i18nc("@option:radio zoom", "Image fitted to the height of the window"), FitHeight)->setToolTip(onlyImage);
    addZoom(i18nc("@option:radio zoom", "Actual size"), FixedZoom, m_zoomPercent)->setToolTip(scrollBars);
    addZoom(i18nc("@option:radio zoom", "Remote desktop resized to the window"), ResizeDesktop)
        ->setToolTip(i18nc("@info:tooltip",
                           "The size also changes for the other users of this desktop, and stays after the session. "
                           "Some servers do not allow it: scroll bars then appear if needed."));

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
    m_layout->addRow(i18nc("@label:listbox", "Zoom:"), m_zoomRow);
    // In line with the first choice: the layout makes the label of a high field higher, unless its height is fixed
    m_layout->labelForField(m_zoomRow)->setFixedHeight(m_zoomPercent->sizeHint().height());
    m_layout->addRow(i18nc("@label:listbox", "Quality:"), m_quality);
    m_layout->addRow(compressionLabel, m_compressionLevel->parentWidget());
    m_layout->addRow(QString(), m_jpeg);
    m_layout->addRow(jpegLabel, m_jpegQuality->parentWidget());
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_rdpColors);
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_vncColors);
    m_layout->addRow(i18nc("@label:listbox", "Size of texts and windows:"), m_desktopScaleRow);

    m_width->setValue(DefaultWidth);
    m_height->setValue(DefaultHeight);
    m_zoom->button(FitWindow)->setChecked(true);
    select(m_quality, MediumQuality, MediumQuality);

    connect(m_quality, &QComboBox::currentIndexChanged, this, &DisplayForm::updateFields);
    connect(m_jpeg, &QCheckBox::toggled, this, &DisplayForm::updateFields);
    connect(m_resolution, &QComboBox::currentIndexChanged, this, &DisplayForm::updateFields);
    connect(m_zoom, &QButtonGroup::idToggled, this, &DisplayForm::updateFields);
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


QSpinBox *DisplayForm::createPercent(const QString &name)
{
    QSpinBox *percent = createNumber(name, ZoomMenu::Minimum, ZoomMenu::Maximum, i18nc("@label:spinbox accessible name", "Zoom in percent"));
    percent->setSuffix(i18nc("@item:valuesuffix percent", " %"));
    percent->setSingleStep(25);
    percent->setValue(DefaultZoom);
    percent->ensurePolished(); // Its height sets the one of the choices
    return percent;
}


QRadioButton *DisplayForm::addZoom(const QString &text, int choice, QSpinBox *percent)
{
    auto *button = new QRadioButton(text, m_zoomRow);
    m_zoom->addButton(button, choice);
    button->setMinimumHeight(m_zoomPercent->sizeHint().height()); // The same for all, with a field or not
    auto *layout = static_cast<QGridLayout *>(m_zoomRow->layout());
    const int row = layout->rowCount();
    layout->addWidget(button, row, 0);
    if (percent) {
        layout->addWidget(percent, row, 1, Qt::AlignLeft);
    }
    return button;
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
    const bool wasRdp = isRdp();
    m_protocol = protocol;
    if (isRdp() != wasRdp) {
        // Each protocol has its own default, and keeps its choice when the user tries the other one
        const ZoomChoice shown{.choice = m_zoom->checkedId(), .percent = m_zoomPercent->value()};
        const ZoomChoice next = std::exchange(m_otherZoom, shown);
        m_zoom->button(next.choice)->setChecked(true);
        m_zoomPercent->setValue(next.percent);
    }
    QString fitDesktop = i18nc("@info:tooltip", "The window takes the size of the remote desktop, up to the size of the screen.");
    if (isRdp()) {
        fitDesktop += QLatin1Char('\n') + i18nc("@info:tooltip", "This has no effect if the resolution follows the window.");
    }
    m_zoom->button(FitDesktop)->setToolTip(fitDesktop);
    m_zoom->button(ResizeDesktop)->setVisible(!isRdp());
    for (QWidget *field : {static_cast<QWidget *>(m_resolution), m_customSize, static_cast<QWidget *>(m_rdpColors), m_desktopScaleRow}) {
        m_layout->setRowVisible(field, isRdp());
    }
    for (QWidget *field : {static_cast<QWidget *>(m_quality),
                           m_compressionLevel->parentWidget(),
                           static_cast<QWidget *>(m_jpeg),
                           m_jpegQuality->parentWidget(),
                           static_cast<QWidget *>(m_vncColors)}) {
        m_layout->setRowVisible(field, !isRdp());
    }
    updateFields();
}


void DisplayForm::loadZoom(const KConfigGroup &group)
{
    m_zoomPercent->setValue(group.readEntry("zoomFactor", DefaultZoom));
    m_zoom->button(zoomChoice(isRdp(), group))->setChecked(true);
}


void DisplayForm::saveZoom(KConfigGroup &group) const
{
    const int choice = m_zoom->checkedId();
    if (isRdp() && choice != FitWindow) {
        group.writeEntry("scaleToSize", false);
    }
    if (hasPercent(choice)) {
        saveUnlessDefault(group, "zoomFactor", m_zoomPercent->value(), DefaultZoom);
    }
    switch (choice) {
    case FitWidth:
    case FitHeight:
        group.writeEntry("windowedFit", choice);
        break;
    case FitWindow:
        if (!isRdp()) { // The default of RDP
            group.writeEntry("windowedScale", true);
        }
        break;
    case ResizeDesktop:
        group.writeEntry("resizeDesktop", true);
        break;
    case FitDesktop:
        group.writeEntry("windowFitsDesktop", true);
        break;
    default: // The actual size is the default
        break;
    }
}


void DisplayForm::load(const KConfigGroup &group)
{
    loadZoom(group);
    if (isRdp()) {
        select(m_resolution, group.readEntry("resolution", FollowWindow), FollowWindow);
        m_width->setValue(group.readEntry("width", DefaultWidth));
        m_height->setValue(group.readEntry("height", DefaultHeight));
        select(m_rdpColors, group.readEntry("colorDepth", RdpBestColors), RdpBestColors);
        select(m_desktopScale, group.readEntry("desktopScaleFactor", ScaleOfScreen), ScaleOfScreen);
        m_customDesktopScale->setValue(group.readEntry("desktopScaleFactorCustom", DefaultDesktopScale));
    } else {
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
                            "windowFitsDesktop",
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

    saveZoom(group);
    if (!isRdp()) {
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
    const int colors = m_rdpColors->currentData().toInt();
    saveUnlessDefault(group, "colorDepth", colors, RdpBestColors);
    saveUnlessDefault(group, "acceleration", colors == RdpBestColors ? BestAcceleration : NoAcceleration, BestAcceleration);
    const int desktopScale = m_desktopScale->currentData().toInt();
    saveUnlessDefault(group, "desktopScaleFactor", desktopScale, ScaleOfScreen);
    if (desktopScale == CustomDesktopScale) {
        group.writeEntry("desktopScaleFactorCustom", m_customDesktopScale->value());
    }
}


bool DisplayForm::fitsDesktop(const QString &protocol, const KConfigGroup &group)
{
    const bool isRdp = protocol == QLatin1String("rdp");
    if (zoomChoice(isRdp, group) != FitDesktop) {
        return false;
    }
    if (!isRdp) {
        return true;
    }
    switch (group.readEntry("resolution", FollowWindow)) {
    case Size1280x720:
    case Size1600x900:
    case Size1920x1080:
    case SizeOfScreen:
    case CustomSize:
        return true;
    default:
        return false; // The desktop takes the size of the window
    }
}


QSizeF DisplayForm::chosenSize(const QString &protocol, const KConfigGroup &group, const QScreen *screen)
{
    if (protocol != QLatin1String("rdp")) {
        return {};
    }
    const qreal scale = screen->devicePixelRatio();
    switch (group.readEntry("resolution", FollowWindow)) {
    case Size1280x720:
        return QSizeF(1280, 720) / scale;
    case Size1600x900:
        return QSizeF(1600, 900) / scale;
    case Size1920x1080:
        return QSizeF(1920, 1080) / scale;
    case SizeOfScreen:
        return screen->size();
    case CustomSize:
        return QSizeF(group.readEntry("width", DefaultWidth), group.readEntry("height", DefaultHeight)) / scale;
    default:
        return {};
    }
}


FormSummary::Lines DisplayForm::summary() const
{
    using FormSummary::line;
    const int choice = m_zoom->checkedId();
    QString zoomText = m_zoom->checkedButton()->text();
    if (choice == FixedZoom) {
        zoomText = m_zoomPercent->text();
    } else if (choice == FitDesktop) {
        zoomText = i18nc("@info %1 is a choice of zoom, %2 the zoom with its percent sign", "%1 (%2)", zoomText, m_zoomPercent->text());
    }
    const FormSummary::Line zoom = line(m_zoomRow, zoomText);
    if (!isRdp()) {
        constexpr auto Detail = FormSummary::Level::Detail;
        FormSummary::Lines lines{zoom, line(m_quality, m_quality->currentText())};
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
    lines.append(zoom);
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
    m_zoomPercent->setEnabled(m_zoom->checkedId() == FixedZoom);
    m_fittedZoomPercent->setEnabled(m_zoom->checkedId() == FitDesktop);
    m_customDesktopScale->setEnabled(m_desktopScale->currentData().toInt() == CustomDesktopScale);
    m_compressionLevel->parentWidget()->setEnabled(isCustomQuality());
    m_jpeg->setEnabled(isCustomQuality());
    m_jpegQuality->parentWidget()->setEnabled(isCustomQuality() && m_jpeg->isChecked());
}

