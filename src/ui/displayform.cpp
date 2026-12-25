/*
    SPDX-FileCopyrightText: 2026 Thomas Nemeth <tnemeth@free.fr>
    SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "displayform.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QSpinBox>

// Values that the engine reads. Its RDP and VNC plugins define them, which the window cannot link to.

// "resolution", RDP
static constexpr int Size1280x720 = 0;
static constexpr int Size1600x900 = 1;
static constexpr int Size1920x1080 = 2;
static constexpr int FollowWindow = 3; // Default
static constexpr int SizeOfScreen = 4;
static constexpr int CustomSize = 5;
static constexpr int FirstSizeOfWindow = 7;
static constexpr int DefaultWidth = 1920;
static constexpr int DefaultHeight = 1080;

// "colorDepth", RDP
static constexpr int RdpBestColors = 0; // Default
static constexpr int Rdp24Bits = 2;
static constexpr int Rdp16Bits = 3;
static constexpr int Rdp8Bits = 4;

// "acceleration", RDP. The accelerated modes always use 32 bits.
static constexpr int BestAcceleration = 0; // Default
static constexpr int NoAcceleration = 3;

// "desktopScaleFactor", RDP
static constexpr int ScaleOfScreen = 0; // Default
static constexpr int NoDesktopScale = 1;
static constexpr int CustomDesktopScale = 2;
static constexpr int DefaultDesktopScale = 100;

// "quality", VNC
static constexpr int HighQuality = 1;
static constexpr int MediumQuality = 2; // Default
static constexpr int LowQuality = 3;
static constexpr int CustomQuality = 4;

// "colorDepth", VNC
static constexpr int VncColorsOfQuality = 0; // Default
static constexpr int Vnc24Bits = 1;
static constexpr int Vnc16Bits = 2;
static constexpr int Vnc8Bits = 3;

static void select(QComboBox *choice, int value, int defaultValue)
{
    const int index = choice->findData(value);
    choice->setCurrentIndex(index >= 0 ? index : choice->findData(defaultValue));
}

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

    m_resizeDesktop = new QCheckBox(i18nc("@option:check", "Resize the remote desktop to the window"), this);
    m_resizeDesktop->setObjectName(QStringLiteral("resizeDesktop"));
    m_resizeDesktop->setToolTip(i18nc("@info:tooltip",
                                      "The size also changes for the other users of this desktop, and stays after the session. "
                                      "Some servers do not allow it."));

    m_scale = new QCheckBox(i18nc("@option:check", "Scale the image to fit the window"), this);
    m_scale->setObjectName(QStringLiteral("scale"));
    m_scale->setToolTip(i18nc("@info:tooltip", "Otherwise, scroll bars appear when the remote desktop is larger than the window."));

    m_quality = createChoice(QStringLiteral("quality"));
    m_quality->addItem(i18nc("@item:inlistbox quality", "High (lossless)"), HighQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Medium"), MediumQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Low (slow connection)"), LowQuality);
    m_quality->addItem(i18nc("@item:inlistbox quality", "Custom (see the Advanced page)"), CustomQuality);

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
    m_layout->addRow(QString(), m_resizeDesktop);
    m_layout->addRow(QString(), m_scale);
    m_layout->addRow(i18nc("@label:listbox", "Quality:"), m_quality);
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_rdpColors);
    m_layout->addRow(i18nc("@label:listbox", "Colors:"), m_vncColors);
    m_layout->addRow(i18nc("@label:listbox", "Size of texts and windows:"), m_desktopScaleRow);

    m_width->setValue(DefaultWidth);
    m_height->setValue(DefaultHeight);
    select(m_quality, MediumQuality, MediumQuality);

    connect(m_scale, &QCheckBox::toggled, this, [this](bool scale) {
        m_scaleChoice = scale;
    });
    connect(m_quality, &QComboBox::currentIndexChanged, this, [this] {
        Q_EMIT customQualityChanged(m_quality->currentData().toInt() == CustomQuality);
    });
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

void DisplayForm::setProtocol(const QString &protocol)
{
    m_protocol = protocol;
    for (QWidget *field : {static_cast<QWidget *>(m_resolution), m_customSize, static_cast<QWidget *>(m_rdpColors), m_desktopScaleRow}) {
        m_layout->setRowVisible(field, isRdp());
    }
    m_layout->setRowVisible(m_resizeDesktop, !isRdp());
    m_layout->setRowVisible(m_quality, !isRdp());
    m_layout->setRowVisible(m_vncColors, !isRdp());
    updateFields();
}

void DisplayForm::load(const KConfigGroup &group)
{
    const char *scaleKey = isRdp() ? "scaleToSize" : "windowedScale";
    m_scaleChoice = group.hasKey(scaleKey) ? std::optional(group.readEntry(scaleKey, isRdp())) : std::nullopt;
    if (isRdp()) {
        select(m_resolution, group.readEntry("resolution", FollowWindow), FollowWindow);
        m_width->setValue(group.readEntry("width", DefaultWidth));
        m_height->setValue(group.readEntry("height", DefaultHeight));
        select(m_rdpColors, group.readEntry("colorDepth", RdpBestColors), RdpBestColors);
        select(m_desktopScale, group.readEntry("desktopScaleFactor", ScaleOfScreen), ScaleOfScreen);
        m_customDesktopScale->setValue(group.readEntry("desktopScaleFactorCustom", DefaultDesktopScale));
    } else {
        m_resizeDesktop->setChecked(group.readEntry("resizeDesktop", false));
        select(m_quality, group.readEntry("quality", MediumQuality), MediumQuality);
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
                            "resizeDesktop",
                            "colorDepth",
                            "acceleration",
                            "desktopScaleFactor",
                            "desktopScaleFactorCustom",
                            "quality"}) {
        group.deleteEntry(key);
    }

    if (m_scaleChoice) {
        group.writeEntry(isRdp() ? "scaleToSize" : "windowedScale", *m_scaleChoice);
    }
    if (!isRdp()) {
        if (m_resizeDesktop->isChecked()) {
            group.writeEntry("resizeDesktop", true);
        }
        saveUnlessDefault(group, "quality", m_quality->currentData().toInt(), MediumQuality);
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

FormSummary::Lines DisplayForm::summary() const
{
    using FormSummary::line;
    if (!isRdp()) {
        const bool custom = m_quality->currentData().toInt() == CustomQuality;
        return {
            line(m_resizeDesktop),
            line(m_scale),
            line(m_quality, custom ? i18nc("@info quality", "Custom") : m_quality->currentText()),
            line(m_vncColors, m_vncColors->currentText()),
        };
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

void DisplayForm::updateFields()
{
    {
        // What the program selects is not a choice of the user
        const QSignalBlocker blocker(m_scale);
        m_scale->setChecked(m_scaleChoice.value_or(isRdp()));
    }
    m_customSize->setEnabled(m_resolution->currentData().toInt() == CustomSize);
    m_customDesktopScale->setEnabled(m_desktopScale->currentData().toInt() == CustomDesktopScale);
}
