/*---------------------------------------------------------*\
| ExtraEffectsPlugin.cpp                                    |
|                                                           |
|   SPDX-License-Identifier: GPL-2.0-or-later               |
\*---------------------------------------------------------*/

#include "ExtraEffectsPlugin.h"

#include <QImage>
#include <QPainter>
#include <QRadialGradient>

#include "ResourceManagerCallback.h"
#include "ExtraEffectsWidget.h"

ExtraEffectsPlugin::ExtraEffectsPlugin()
{
}

ExtraEffectsPlugin::~ExtraEffectsPlugin()
{
    if(effectEngine)
    {
        effectEngine->stop();
    }
}

static QImage makeIcon(int size)
{
    QImage img(size, size, QImage::Format_ARGB32);
    img.fill(Qt::transparent);

    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing);

    const QColor colors[] = { QColor(0, 255, 120), QColor(0, 160, 255), QColor(160, 60, 255), QColor(255, 80, 0) };
    const QPointF centers[] = { QPointF(0.32, 0.32), QPointF(0.68, 0.32), QPointF(0.32, 0.68), QPointF(0.68, 0.68) };

    for(int i = 0; i < 4; i++)
    {
        QPointF c(centers[i].x() * size, centers[i].y() * size);
        QRadialGradient g(c, size * 0.3);
        g.setColorAt(0.0, colors[i]);
        g.setColorAt(1.0, Qt::transparent);
        p.setBrush(g);
        p.setPen(Qt::NoPen);
        p.drawEllipse(c, size * 0.3, size * 0.3);
    }
    p.end();
    return img;
}

/*=========================================================*\
| Plugin information                                        |
\*=========================================================*/
OpenRGBPluginInfo ExtraEffectsPlugin::GetPluginInfo()
{
    OpenRGBPluginInfo info;
    info.Name            = "Extra Effects";
    info.Description     = "Nine extra lighting effects: Aurora Borealis, Candle Flicker, Ocean Waves, Ripple, "
                           "Bouncing Balls, Meteor Shower, Matrix Code Rain, Heartbeat and Police Strobe";
    info.Version         = EXTRA_EFFECTS_VERSION;
    info.Commit          = "";
    info.URL             = "";
    info.Icon            = makeIcon(64);
    info.Location        = OPENRGB_PLUGIN_LOCATION_TOP;
    info.Label           = "Extra Effects";
    info.TabIconString   = "";
    info.TabIcon         = makeIcon(16);
    info.ProtocolVersion = 0;
    return info;
}

unsigned int ExtraEffectsPlugin::GetPluginAPIVersion()
{
    return OPENRGB_PLUGIN_API_VERSION;
}

/*=========================================================*\
| Lifecycle                                                 |
\*=========================================================*/
void ExtraEffectsPlugin::Load(OpenRGBPluginAPIInterface* plugin_api_ptr)
{
    api          = plugin_api_ptr;
    effectEngine = std::make_unique<EffectEngine>(api);

    try
    {
        effectEngine->fromJson(api->GetSettings(EXTRA_EFFECTS_SETTINGS_KEY));
    }
    catch(...)
    {
    }

    /* Devices may already be detected if the plugin was enabled after startup */
    effectEngine->refreshControllers();

    if(effectEngine->autoStart() && !effectEngine->devices().empty() && api->GetDetectionPercent() >= 100)
    {
        effectEngine->start();
        autostartDone = true;
    }
}

QWidget* ExtraEffectsPlugin::GetWidget()
{
    ExtraEffectsWidget* w = new ExtraEffectsWidget(this);
    widget = w;
    return w;
}

QMenu* ExtraEffectsPlugin::GetTrayMenu()
{
    return nullptr;
}

void ExtraEffectsPlugin::Unload()
{
    if(effectEngine)
    {
        effectEngine->stop();
    }
}

void ExtraEffectsPlugin::saveSettings()
{
    if(api && effectEngine)
    {
        api->SetSettings(EXTRA_EFFECTS_SETTINGS_KEY, effectEngine->toJson());
        api->SaveSettings();
    }
}

/*=========================================================*\
| Profiles                                                  |
\*=========================================================*/
void ExtraEffectsPlugin::OnProfileAboutToLoad()
{
    /* Stop so the profile's hardware modes are not overwritten.  OnProfileLoad restarts if needed. */
    if(effectEngine)
    {
        effectEngine->stop();
        emit stateChanged();
    }
}

void ExtraEffectsPlugin::OnProfileLoad(nlohmann::json profile_data)
{
    if(!effectEngine || !profile_data.is_object() || profile_data.empty())
    {
        return;
    }

    effectEngine->fromJson(profile_data);

    if(profile_data.contains("running") && profile_data["running"].is_boolean() && profile_data["running"].get<bool>())
    {
        effectEngine->start();
    }
    else
    {
        effectEngine->stop();
    }

    emit stateChanged();
}

nlohmann::json ExtraEffectsPlugin::OnProfileSave()
{
    if(!effectEngine)
    {
        return nlohmann::json();
    }

    nlohmann::json j = effectEngine->toJson();
    j["running"]     = effectEngine->isRunning();
    return j;
}

unsigned char* ExtraEffectsPlugin::OnSDKCommand(unsigned int, unsigned char*, unsigned int* pkt_size)
{
    if(pkt_size)
    {
        *pkt_size = 0;
    }
    return nullptr;
}

/*=========================================================*\
| Update signals from OpenRGB                               |
\*=========================================================*/
void ExtraEffectsPlugin::ProfileManagerUpdated(unsigned int)
{
}

void ExtraEffectsPlugin::ResourceManagerUpdated(unsigned int update_reason)
{
    if(!effectEngine)
    {
        return;
    }

    switch(update_reason)
    {
        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_STARTED:
            /* Controllers are about to be destroyed; stop touching them right away */
            effectEngine->dropControllers();
            emit devicesChanged();
            break;

        case RESOURCEMANAGER_UPDATE_REASON_DEVICE_LIST_UPDATED:
            /* Handled synchronously: OpenRGB signals this before freeing removed controllers */
            effectEngine->refreshControllers();
            emit devicesChanged();
            break;

        case RESOURCEMANAGER_UPDATE_REASON_DETECTION_COMPLETE:
            effectEngine->refreshControllers();
            emit devicesChanged();

            if(effectEngine->autoStart() && !autostartDone)
            {
                autostartDone = true;
                effectEngine->start();
                emit stateChanged();
            }
            break;

        default:
            break;
    }
}

void ExtraEffectsPlugin::SettingsManagerUpdated(unsigned int)
{
}
