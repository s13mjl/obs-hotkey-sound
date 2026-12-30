/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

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

} // namespace HotkeyRouter
