/*---------------------------------------------------------*\
| ExtraEffectsWidget.cpp                                    |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "ExtraEffectsWidget.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSlider>
#include <QSpinBox>
#include <QVBoxLayout>

#include "ExtraEffectsPlugin.h"
#include "EffectEngine.h"

static const int ROLE_NAME     = Qt::UserRole;
static const int ROLE_LOCATION = Qt::UserRole + 1;

static QString swatchStyle(RGBColor c)
{
    return QString("QPushButton { background-color: rgb(%1,%2,%3); border: 1px solid #666; border-radius: 3px; min-width: 56px; min-height: 20px; }")
        .arg(RGBGetRValue(c)).arg(RGBGetGValue(c)).arg(RGBGetBValue(c));
}

ExtraEffectsWidget::ExtraEffectsWidget(ExtraEffectsPlugin* p, QWidget* parent)
    : QWidget(parent), plugin(p), engine(p->engine())
{
    saveTimer.setSingleShot(true);
    saveTimer.setInterval(400);
    connect(&saveTimer, &QTimer::timeout, this, [this]() { plugin->saveSettings(); });

    buildUi();
    reloadDevices();
    syncFromEngine();

    /* Plugin signals may come from OpenRGB's detection thread; AutoConnection queues them to the GUI thread */
    connect(plugin, &ExtraEffectsPlugin::devicesChanged, this, &ExtraEffectsWidget::reloadDevices);
    connect(plugin, &ExtraEffectsPlugin::stateChanged,   this, &ExtraEffectsWidget::syncFromEngine);
}

/*=========================================================*\
| Layout                                                    |
\*=========================================================*/
void ExtraEffectsWidget::buildUi()
{
    QHBoxLayout* root = new QHBoxLayout(this);

    /*-----------------------------------------------------*\
    | Devices                                               |
    \*-----------------------------------------------------*/
    QGroupBox*   devBox    = new QGroupBox("Devices", this);
    QVBoxLayout* devLayout = new QVBoxLayout(devBox);
    deviceList             = new QListWidget(devBox);
    deviceList->setToolTip("Checked devices are driven by the effect");
    devLayout->addWidget(deviceList);

    QHBoxLayout* devButtons = new QHBoxLayout();
    QPushButton* allBtn     = new QPushButton("All", devBox);
    QPushButton* noneBtn    = new QPushButton("None", devBox);
    devButtons->addWidget(allBtn);
    devButtons->addWidget(noneBtn);
    devLayout->addLayout(devButtons);

    connect(allBtn,  &QPushButton::clicked, this, [this]() { engine->setAllSelected(true);  reloadDevices(); scheduleSave(); });
    connect(noneBtn, &QPushButton::clicked, this, [this]() { engine->setAllSelected(false); reloadDevices(); scheduleSave(); });
    connect(deviceList, &QListWidget::itemChanged, this, &ExtraEffectsWidget::onDeviceItemChanged);

    /*-----------------------------------------------------*\
    | Effects                                               |
    \*-----------------------------------------------------*/
    QGroupBox*   fxBox    = new QGroupBox("Effects", this);
    QVBoxLayout* fxLayout = new QVBoxLayout(fxBox);
    QLineEdit*   search   = new QLineEdit(fxBox);
    search->setPlaceholderText(QString("Search %1 effects...").arg((int)xfx::registry().size()));
    search->setClearButtonEnabled(true);
    fxLayout->addWidget(search);
    effectList            = new QListWidget(fxBox);
    for(const xfx::EffectInfo& info : xfx::registry())
    {
        effectList->addItem(QString::fromStdString(info.name));
    }
    fxLayout->addWidget(effectList);

    descLabel = new QLabel(fxBox);
    descLabel->setWordWrap(true);
    descLabel->setMinimumHeight(48);
    fxLayout->addWidget(descLabel);

    connect(effectList, &QListWidget::currentRowChanged, this, &ExtraEffectsWidget::onEffectSelected);
    connect(search, &QLineEdit::textChanged, this, [this](const QString& text)
    {
        for(int i = 0; i < effectList->count(); i++)
        {
            QListWidgetItem* item = effectList->item(i);
            QString desc = QString::fromStdString(xfx::registry()[i].description);
            bool match = text.isEmpty() || item->text().contains(text, Qt::CaseInsensitive) || desc.contains(text, Qt::CaseInsensitive);
            item->setHidden(!match);
        }
    });

    /*-----------------------------------------------------*\
    | Global settings                                       |
    \*-----------------------------------------------------*/
    QWidget*     right       = new QWidget(this);
    QVBoxLayout* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(0, 0, 0, 0);

    runButton = new QPushButton(right);
    runButton->setMinimumHeight(36);
    connect(runButton, &QPushButton::clicked, this, &ExtraEffectsWidget::onRunClicked);
    rightLayout->addWidget(runButton);

    QGroupBox*   globalBox  = new QGroupBox("Settings", right);
    QFormLayout* globalForm = new QFormLayout(globalBox);

    auto makeSliderRow = [&](QSlider*& slider, QLabel*& label, int mn, int mx) -> QWidget*
    {
        QWidget*     row = new QWidget(globalBox);
        QHBoxLayout* hl  = new QHBoxLayout(row);
        hl->setContentsMargins(0, 0, 0, 0);
        slider = new QSlider(Qt::Horizontal, row);
        slider->setRange(mn, mx);
        label  = new QLabel(row);
        label->setMinimumWidth(44);
        hl->addWidget(slider);
        hl->addWidget(label);
        return row;
    };

    globalForm->addRow("Speed",      makeSliderRow(speedSlider,  speedLabel,  1, 100));
    globalForm->addRow("Brightness", makeSliderRow(brightSlider, brightLabel, 0, 100));

    fpsSpin = new QSpinBox(globalBox);
    fpsSpin->setRange(5, 60);
    fpsSpin->setSuffix(" fps");
    fpsSpin->setToolTip("Frames per second sent to your devices. Lower this if a device lags.");
    globalForm->addRow("Frame rate", fpsSpin);

    reverseCheck = new QCheckBox("Reverse LED strips", globalBox);
    reverseCheck->setToolTip("Flip the direction of linear zones (strips, fans, RAM)");
    globalForm->addRow(reverseCheck);

    autostartCheck = new QCheckBox("Start automatically with OpenRGB", globalBox);
    globalForm->addRow(autostartCheck);

    rightLayout->addWidget(globalBox);

    connect(speedSlider, &QSlider::valueChanged, this, [this](int v)
    {
        engine->setSpeed(v);
        speedLabel->setText(QString("%1x").arg(EffectEngine::speedMultiplier(v), 0, 'f', 2));
        scheduleSave();
    });
    connect(brightSlider, &QSlider::valueChanged, this, [this](int v)
    {
        engine->setBrightness(v);
        brightLabel->setText(QString("%1%").arg(v));
        scheduleSave();
    });
    connect(fpsSpin, QOverload<int>::of(&QSpinBox::valueChanged), this, [this](int v) { engine->setFps(v); scheduleSave(); });
    connect(reverseCheck,   &QCheckBox::toggled, this, [this](bool v) { engine->setReverseStrips(v); scheduleSave(); });
    connect(autostartCheck, &QCheckBox::toggled, this, [this](bool v) { engine->setAutoStart(v);     scheduleSave(); });

    /*-----------------------------------------------------*\
    | Effect options (rebuilt per effect)                   |
    \*-----------------------------------------------------*/
    paramBox       = new QGroupBox("Effect options", right);
    paramBoxLayout = new QVBoxLayout(paramBox);
    paramBoxLayout->addStretch(1);

    QScrollArea* scroll = new QScrollArea(right);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(paramBox);
    rightLayout->addWidget(scroll, 1);

    root->addWidget(devBox, 3);
    root->addWidget(fxBox,  2);
    root->addWidget(right,  4);
}

void ExtraEffectsWidget::buildParamPanel(int effect)
{
    if(paramPanel)
    {
        paramBoxLayout->removeWidget(paramPanel);
        paramPanel->hide();
        paramPanel->deleteLater();
        paramPanel = nullptr;
    }

    const std::vector<xfx::EffectInfo>& reg = xfx::registry();
    if(effect < 0 || effect >= (int)reg.size())
    {
        return;
    }

    const xfx::EffectInfo& info   = reg[effect];
    xfx::ParamValues       values = engine->params(effect);

    paramBox->setTitle(QString::fromStdString(info.name) + " options");

    paramPanel         = new QWidget(paramBox);
    QFormLayout* form  = new QFormLayout(paramPanel);

    for(const xfx::ParamDef& def : info.params)
    {
        QString  label = QString::fromStdString(def.label);
        QString  tip   = QString::fromStdString(def.tooltip);
        QWidget* field = nullptr;
        std::string key = def.key;

        switch(def.type)
        {
            case xfx::ParamType::Slider:
            {
                QWidget*     row = new QWidget(paramPanel);
                QHBoxLayout* hl  = new QHBoxLayout(row);
                hl->setContentsMargins(0, 0, 0, 0);
                QSlider* s = new QSlider(Qt::Horizontal, row);
                s->setRange((int)def.min, (int)def.max);
                s->setValue((int)std::lround(values.get(key, def.def)));
                QLabel* v = new QLabel(QString::number(s->value()), row);
                v->setMinimumWidth(32);
                hl->addWidget(s);
                hl->addWidget(v);
                connect(s, &QSlider::valueChanged, this, [this, effect, key, v](int val)
                {
                    engine->setParam(effect, key, (float)val);
                    v->setText(QString::number(val));
                    scheduleSave();
                });
                field = row;
                break;
            }

            case xfx::ParamType::Color:
            {
                QPushButton* b = new QPushButton(paramPanel);
                RGBColor     c = values.col.count(key) ? values.col[key] : def.defColor;
                b->setStyleSheet(swatchStyle(c));
                connect(b, &QPushButton::clicked, this, [this, effect, key, b, label]()
                {
                    xfx::ParamValues cur = engine->params(effect);
                    RGBColor  orig       = cur.col[key];
                    QColor    initial(RGBGetRValue(orig), RGBGetGValue(orig), RGBGetBValue(orig));

                    QColorDialog dlg(initial, this);
                    dlg.setWindowTitle(label);
                    connect(&dlg, &QColorDialog::currentColorChanged, this, [this, effect, key, b](const QColor& q)
                    {
                        RGBColor rc = ToRGBColor((unsigned int)q.red(), (unsigned int)q.green(), (unsigned int)q.blue());
                        engine->setParamColor(effect, key, rc);      /* live preview on the LEDs */
                        b->setStyleSheet(swatchStyle(rc));
                    });

                    if(dlg.exec() == QDialog::Accepted)
                    {
                        QColor   q  = dlg.selectedColor();
                        RGBColor rc = ToRGBColor((unsigned int)q.red(), (unsigned int)q.green(), (unsigned int)q.blue());
                        engine->setParamColor(effect, key, rc);
                        b->setStyleSheet(swatchStyle(rc));
                        scheduleSave();
                    }
                    else
                    {
                        engine->setParamColor(effect, key, orig);
                        b->setStyleSheet(swatchStyle(orig));
                    }
                });
                field = b;
                break;
            }

            case xfx::ParamType::Toggle:
            {
                QCheckBox* cb = new QCheckBox(label, paramPanel);
                cb->setChecked(values.flag(key));
                connect(cb, &QCheckBox::toggled, this, [this, effect, key](bool on)
                {
                    engine->setParam(effect, key, on ? 1.0f : 0.0f);
                    scheduleSave();
                });
                cb->setToolTip(tip);
                form->addRow(cb);
                continue;
            }

            case xfx::ParamType::Choice:
            {
                QComboBox* combo = new QComboBox(paramPanel);
                for(const std::string& ch : def.choices)
                {
                    combo->addItem(QString::fromStdString(ch));
                }
                combo->setCurrentIndex(values.choice(key));
                connect(combo, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this, effect, key](int idx)
                {
                    engine->setParam(effect, key, (float)idx);
                    scheduleSave();
                });
                field = combo;
                break;
            }
        }

        if(field)
        {
            field->setToolTip(tip);
            QLabel* l = new QLabel(label, paramPanel);
            l->setToolTip(tip);
            form->addRow(l, field);
        }
    }

    QPushButton* resetBtn = new QPushButton("Reset to defaults", paramPanel);
    connect(resetBtn, &QPushButton::clicked, this, [this, effect]()
    {
        engine->resetParams(effect);
        scheduleSave();
        /* Rebuild after this click handler returns */
        QTimer::singleShot(0, this, [this, effect]() { buildParamPanel(effect); });
    });
    form->addRow(resetBtn);

    paramBoxLayout->insertWidget(0, paramPanel);
}

/*=========================================================*\
| Sync                                                      |
\*=========================================================*/
void ExtraEffectsWidget::reloadDevices()
{
    QSignalBlocker block(deviceList);
    deviceList->clear();

    std::vector<DeviceEntry> devs = engine->devices();
    for(const DeviceEntry& d : devs)
    {
        QListWidgetItem* item = new QListWidgetItem(QString::fromStdString(d.label), deviceList);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(d.selected ? Qt::Checked : Qt::Unchecked);
        item->setData(ROLE_NAME,     QString::fromStdString(d.key.name));
        item->setData(ROLE_LOCATION, QString::fromStdString(d.key.location));
        item->setToolTip(QString::fromStdString(d.key.location));
    }

    if(devs.empty())
    {
        QListWidgetItem* item = new QListWidgetItem("No devices detected yet", deviceList);
        item->setFlags(Qt::NoItemFlags);
    }
}

void ExtraEffectsWidget::syncFromEngine()
{
    {
        QSignalBlocker b1(speedSlider), b2(brightSlider), b3(fpsSpin), b4(reverseCheck), b5(autostartCheck), b6(effectList);

        speedSlider->setValue(engine->speed());
        brightSlider->setValue(engine->brightness());
        fpsSpin->setValue(engine->fps());
        reverseCheck->setChecked(engine->reverseStrips());
        autostartCheck->setChecked(engine->autoStart());
        effectList->setCurrentRow(engine->effectIndex());
    }

    speedLabel->setText(QString("%1x").arg(EffectEngine::speedMultiplier(engine->speed()), 0, 'f', 2));
    brightLabel->setText(QString("%1%").arg(engine->brightness()));

    int idx = engine->effectIndex();
    descLabel->setText(QString::fromStdString(xfx::registry()[idx].description));
    buildParamPanel(idx);
    updateSpeedEnabled();
    updateRunButton();
    reloadDevices();
}

void ExtraEffectsWidget::onDeviceItemChanged(QListWidgetItem* item)
{
    if(!(item->flags() & Qt::ItemIsUserCheckable))
    {
        return;
    }

    DeviceKey key;
    key.name     = item->data(ROLE_NAME).toString().toStdString();
    key.location = item->data(ROLE_LOCATION).toString().toStdString();
    engine->setDeviceSelected(key, item->checkState() == Qt::Checked);
    scheduleSave();
}

void ExtraEffectsWidget::onEffectSelected(int row)
{
    if(row < 0 || row >= (int)xfx::registry().size())
    {
        return;
    }

    engine->setEffectIndex(row);
    descLabel->setText(QString::fromStdString(xfx::registry()[row].description));
    buildParamPanel(row);
    updateSpeedEnabled();
    scheduleSave();
}

void ExtraEffectsWidget::onRunClicked()
{
    if(engine->isRunning()) engine->stop();
    else                    engine->start();
    updateRunButton();
}

void ExtraEffectsWidget::updateRunButton()
{
    bool on = engine->isRunning();
    runButton->setText(on ? "Stop effect" : "Start effect");
}

void ExtraEffectsWidget::updateSpeedEnabled()
{
    bool uses = xfx::registry()[engine->effectIndex()].usesSpeed;
    speedSlider->setEnabled(uses);
    speedSlider->setToolTip(uses ? "" : "This effect uses its own timing (see its options)");
}

void ExtraEffectsWidget::scheduleSave()
{
    saveTimer.start();
}
