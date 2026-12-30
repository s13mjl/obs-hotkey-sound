/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <obs-frontend-api.h>

namespace HotkeyRouter {

/*
 * Installs the global hotkey callback router. Must be called on the UI thread
 * after the OBS frontend finished loading (OBS_FRONTEND_EVENT_FINISHED_LOADING),
 * otherwise the OBS frontend itself would overwrite the routing function.
 */
void Install();

/* Called on OBS_FRONTEND_EVENT_EXIT: stop forwarding events to the frontend. */
void Shutdown();

bool IsInstalled();

/*
 * Feed every OBS frontend event here. The router uses them to detect whether
 * a hotkey action really took effect before playing the cue.
 */
void NotifyFrontendEvent(enum obs_frontend_event event);

} // namespace HotkeyRouter
