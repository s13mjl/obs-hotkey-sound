/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include "hotkey-router.h"

#include "settings.h"
#include "sound-player.h"

#include <obs-frontend-api.h>
#include <obs-hotkey.h>
#include <obs-module.h>
#include <plugin-support.h>

#include <QMetaObject>
#include <QObject>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <string>

namespace {

std::atomic<bool> g_installed{false};
std::atomic<bool> g_shutting_down{false};
std::atomic<bool> g_first_play_logged{false};
std::atomic<bool> g_play_failure_logged{false};
std::atomic<bool> g_fallback_logged{false};
std::atomic<int64_t> g_last_play_ms{0};

/* One physical key can be bound to several hotkeys (or repeat very fast);
 * throttle a little so the cue does not stack on top of itself. */
constexpr int64_t kMinPlayIntervalMs = 30;

int64_t NowMs()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void RouteHotkey(void * /*data*/, obs_hotkey_id id, bool pressed)
{
	if (g_shutting_down.load(std::memory_order_relaxed))
		return;

	if (pressed) {
		SettingsStore &store = SettingsStore::Instance();
		const PluginSettings settings = store.Snapshot();
		if (settings.enabled) {
			const std::string path = store.ResolveSoundPath(settings.sound_path);
			if (!path.empty()) {
				const int64_t now = NowMs();
				const int64_t last = g_last_play_ms.load(std::memory_order_relaxed);
				if (now - last >= kMinPlayIntervalMs) {
					g_last_play_ms.store(now, std::memory_order_relaxed);
					if (SoundPlayer::PlayFile(path)) {
						if (!g_first_play_logged.exchange(true))
							obs_log(LOG_INFO, "hotkey cue played: %s", path.c_str());
					} else if (!g_play_failure_logged.exchange(true)) {
						obs_log(LOG_WARNING, "failed to play hotkey cue: %s", path.c_str());
					}
				}
			}
		}
	}

	/* Keep OBS' own hotkey handling intact: hand the event back to the
	 * frontend, which queues it onto the UI thread (OBSBasic::ProcessHotkey). */
	void *main_window = obs_frontend_get_main_window();
	if (main_window) {
		const bool queued = QMetaObject::invokeMethod(
			static_cast<QObject *>(main_window), "ProcessHotkey", Qt::QueuedConnection,
			Q_ARG(obs_hotkey_id, id), Q_ARG(bool, pressed));
		if (queued)
			return;
		if (!g_fallback_logged.exchange(true))
			obs_log(LOG_WARNING, "frontend ProcessHotkey unavailable, invoking hotkey callback directly");
	}

	/* Fallback if the frontend slot could not be reached. */
	obs_hotkey_trigger_routed_callback(id, pressed);
}

} // namespace

namespace HotkeyRouter {

void Install()
{
	if (g_installed.load())
		return;

	g_shutting_down.store(false);
	obs_hotkey_enable_callback_rerouting(true);
	obs_hotkey_set_callback_routing_func(RouteHotkey, nullptr);
	g_installed.store(true);
	obs_log(LOG_INFO, "hotkey callback routing installed");
}

void Shutdown()
{
	if (!g_installed.load())
		return;

	g_shutting_down.store(true);
	obs_log(LOG_INFO, "hotkey callback routing shutting down");
}

bool IsInstalled()
{
	return g_installed.load();
}

} // namespace HotkeyRouter
