/*---------------------------------------------------------*\
| ExtraEffectsPlugin.h                                      |
|                                                           |
|   OpenRGB plugin entry point                              |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#pragma once

#include <memory>

#include <QObject>
#include <QPointer>
#include <QWidget>

#include "OpenRGBPluginInterface.h"
#include "EffectEngine.h"

#define EXTRA_EFFECTS_SETTINGS_KEY  "ExtraEffectsPlugin"
#define EXTRA_EFFECTS_VERSION       "1.0.0"

class ExtraEffectsPlugin : public QObject, public OpenRGBPluginInterface
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID OpenRGBPluginInterface_IID FILE "ExtraEffectsPlugin.json")
    Q_INTERFACES(OpenRGBPluginInterface)

public:
    ExtraEffectsPlugin();
    ~ExtraEffectsPlugin() override;

    /*-----------------------------------------------------*\
    | OpenRGBPluginInterface                                |
    \*-----------------------------------------------------*/
    OpenRGBPluginInfo   GetPluginInfo() override;
    unsigned int        GetPluginAPIVersion() override;

    void                Load(OpenRGBPluginAPIInterface* plugin_api_ptr) override;
    QWidget*            GetWidget() override;
    QMenu*              GetTrayMenu() override;
    void                Unload() override;
    void                OnProfileAboutToLoad() override;
    void                OnProfileLoad(nlohmann::json profile_data) override;
    nlohmann::json      OnProfileSave() override;
    unsigned char*      OnSDKCommand(unsigned int pkt_id, unsigned char* pkt_data, unsigned int* pkt_size) override;

    void                ProfileManagerUpdated(unsigned int update_reason) override;
    void                ResourceManagerUpdated(unsigned int update_reason) override;
    void                SettingsManagerUpdated(unsigned int update_reason) override;

    /*-----------------------------------------------------*\
    | Used by the widget                                    |
    \*-----------------------------------------------------*/
    EffectEngine*       engine() { return effectEngine.get(); }
    void                saveSettings();

signals:
    void                devicesChanged();   /* device list changed (may be emitted from any thread) */
    void                stateChanged();     /* config or run state changed outside the widget       */

private:
    OpenRGBPluginAPIInterface*      api = nullptr;
    std::unique_ptr<EffectEngine>   effectEngine;
    QPointer<QWidget>               widget;
    bool                            autostartDone = false;
};
