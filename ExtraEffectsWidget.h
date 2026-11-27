/*---------------------------------------------------------*\
| ExtraEffectsWidget.h                                      |
|                                                           |
|   The "Extra Effects" tab shown inside OpenRGB            |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <QWidget>
#include <QTimer>

class QCheckBox;
class QGroupBox;
class QLabel;
class QListWidget;
class QListWidgetItem;
class QPushButton;
class QSlider;
class QSpinBox;
class QVBoxLayout;

class EffectEngine;
class ExtraEffectsPlugin;

class ExtraEffectsWidget : public QWidget
{
    Q_OBJECT

public:
    explicit ExtraEffectsWidget(ExtraEffectsPlugin* plugin, QWidget* parent = nullptr);

private slots:
    void            reloadDevices();
    void            syncFromEngine();
    void            onDeviceItemChanged(QListWidgetItem* item);
    void            onEffectSelected(int row);
    void            onRunClicked();

private:
    void            buildUi();
    void            buildParamPanel(int effect);
    void            updateRunButton();
    void            updateSpeedEnabled();
    void            scheduleSave();

    ExtraEffectsPlugin* plugin;
    EffectEngine*       engine;

    QListWidget*    deviceList      = nullptr;
    QListWidget*    effectList      = nullptr;
    QLabel*         descLabel       = nullptr;
    QPushButton*    runButton       = nullptr;
    QSlider*        speedSlider     = nullptr;
    QLabel*         speedLabel      = nullptr;
    QSlider*        brightSlider    = nullptr;
    QLabel*         brightLabel     = nullptr;
    QSpinBox*       fpsSpin         = nullptr;
    QCheckBox*      reverseCheck    = nullptr;
    QCheckBox*      autostartCheck  = nullptr;
    QGroupBox*      paramBox        = nullptr;
    QVBoxLayout*    paramBoxLayout  = nullptr;
    QWidget*        paramPanel      = nullptr;

    QTimer          saveTimer;
};
