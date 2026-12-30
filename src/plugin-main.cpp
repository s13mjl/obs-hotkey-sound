/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program. If not, see <https://www.gnu.org/licenses/>
*/

#include "hotkey-router.h"
#include "settings-dialog.h"
#include "settings.h"

#include <obs-frontend-api.h>
#include <obs-module.h>
#include <plugin-support.h>

#include <QAction>
#include <QObject>

OBS_DECLARE_MODULE()
OBS_MODULE_USE_DEFAULT_LOCALE(PLUGIN_NAME, "en-US")

static void OnFrontendEvent(enum obs_frontend_event event, void * /*data*/)
{
	HotkeyRouter::NotifyFrontendEvent(event);

	switch (event) {
	case OBS_FRONTEND_EVENT_FINISHED_LOADING:
		/* The OBS frontend installs its own hotkey router while starting up.
		 * Take over only once loading has finished so that our router stays
		 * in place, and forward every event back to the frontend. */
		HotkeyRouter::Install();
		break;
	case OBS_FRONTEND_EVENT_EXIT:
		HotkeyRouter::Shutdown();
		break;
	default:
		break;
	}
}

bool obs_module_load(void)
{
	SettingsStore::Instance().Init();

	QAction *action = static_cast<QAction *>(obs_frontend_add_tools_menu_qaction(obs_module_text("MenuTitle")));
	if (action) {
		QObject::connect(action, &QAction::triggered, []() { SettingsDialog::Show(); });
	} else {
		obs_log(LOG_WARNING, "failed to add the Tools menu entry");
	}

	obs_frontend_add_event_callback(OnFrontendEvent, nullptr);

	obs_log(LOG_INFO, "loaded (version %s)", PLUGIN_VERSION);
	return true;
}

void obs_module_unload(void)
{
	obs_frontend_remove_event_callback(OnFrontendEvent, nullptr);
	obs_log(LOG_INFO, "unloaded");
}
