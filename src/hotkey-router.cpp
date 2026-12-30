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

#include <callback/signal.h>
#include <obs-frontend-api.h>
#include <obs-hotkey.h>
#include <obs-module.h>
#include <plugin-support.h>

#include <QMetaObject>
#include <QObject>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>

namespace {

std::atomic<bool> g_installed{false};
std::atomic<bool> g_shutting_down{false};
std::atomic<bool> g_fallback_logged{false};

/*
 * "Effect confirmation" state.
 *
 * With require_effect enabled (the default) a hotkey press does not play a cue
 * immediately. Instead it opens a short window (kEffectWindowMs) in which OBS
 * has to report a real state change (frontend event or source signal). Only
 * then the cue is played. Hotkeys that are pressed but do nothing (wrong
 * state, failed start, disabled action, ...) stay silent.
 */
std::atomic<bool> g_pending{false};
std::atomic<int64_t> g_pending_since{0};
std::atomic<int64_t> g_last_play_ms{0};

constexpr int64_t kEffectWindowMs = 3000;
constexpr int64_t kMinPlayIntervalMs = 30;

/* Output states tracked on the UI thread (frontend event callback) so that a
 * failed start - which also emits a STOPPED event - is not mistaken for a
 * successful stop. */
bool g_recording_active = false;
bool g_streaming_active = false;
bool g_replay_active = false;
bool g_vcam_active = false;

int64_t NowMs()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void PlayCue(const char *reason)
{
	SettingsStore &store = SettingsStore::Instance();
	const PluginSettings settings = store.Snapshot();
	if (!settings.enabled)
		return;

	const std::string path = store.ResolveSoundPath(settings.sound_path);
	if (path.empty())
		return;

	const int64_t now = NowMs();
	const int64_t last = g_last_play_ms.load(std::memory_order_relaxed);
	if (now - last < kMinPlayIntervalMs)
		return;
	g_last_play_ms.store(now, std::memory_order_relaxed);

	if (SoundPlayer::PlayFile(path))
		obs_log(LOG_INFO, "hotkey cue played (%s): %s", reason, path.c_str());
	else
		obs_log(LOG_WARNING, "failed to play hotkey cue (%s): %s", reason, path.c_str());
}

void NotifyEffectObserved(const char *reason)
{
	if (!g_pending.load(std::memory_order_acquire))
		return;

	const int64_t since = g_pending_since.load(std::memory_order_relaxed);
	const int64_t now = NowMs();
	if (now - since > kEffectWindowMs) {
		g_pending.store(false, std::memory_order_release);
		return;
	}

	if (!g_pending.exchange(false, std::memory_order_acq_rel))
		return;

	PlayCue(reason);
}

/* ---- libobs source signals (mute / volume / filter toggle / visibility) ---- */

void OnMuteSignal(void * /*data*/, calldata_t * /*params*/)
{
	NotifyEffectObserved("mute");
}

void OnVolumeSignal(void * /*data*/, calldata_t * /*params*/)
{
	NotifyEffectObserved("volume");
}

void OnEnableSignal(void * /*data*/, calldata_t * /*params*/)
{
	NotifyEffectObserved("filter toggled");
}

void OnItemVisibleSignal(void * /*data*/, calldata_t * /*params*/)
{
	NotifyEffectObserved("source visibility");
}

void ConnectSourceSignals(obs_source_t *source)
{
	if (!source)
		return;

	signal_handler_t *handler = obs_source_get_signal_handler(source);
	if (!handler)
		return;

	signal_handler_connect(handler, "mute", OnMuteSignal, nullptr);
	signal_handler_connect(handler, "volume", OnVolumeSignal, nullptr);
	signal_handler_connect(handler, "enable", OnEnableSignal, nullptr);
	signal_handler_connect(handler, "item_visible", OnItemVisibleSignal, nullptr);
}

bool ConnectExistingSource(void * /*param*/, obs_source_t *source)
{
	ConnectSourceSignals(source);
	return true;
}

void OnGlobalSignal(void * /*data*/, const char *signal, calldata_t *params)
{
	if (!signal || !params)
		return;

	if (std::strcmp(signal, "source_create") == 0) {
		obs_source_t *source = static_cast<obs_source_t *>(calldata_ptr(params, "source"));
		ConnectSourceSignals(source);
	}
}

/* ---- hotkey callback router ---- */

void RouteHotkey(void * /*data*/, obs_hotkey_id id, bool pressed)
{
	if (g_shutting_down.load(std::memory_order_relaxed))
		return;

	if (pressed) {
		const PluginSettings settings = SettingsStore::Instance().Snapshot();
		if (settings.enabled) {
			if (settings.require_effect) {
				/* Wait for OBS to confirm the action took effect. */
				g_pending_since.store(NowMs(), std::memory_order_relaxed);
				g_pending.store(true, std::memory_order_release);
			} else {
				PlayCue("triggered");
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

	/* Snapshot current output states (normally all idle right after startup,
	 * but read them anyway to stay correct). */
	g_recording_active = obs_frontend_recording_active();
	g_streaming_active = obs_frontend_streaming_active();
	g_replay_active = obs_frontend_replay_buffer_active();
	g_vcam_active = obs_frontend_virtualcam_active();

	obs_hotkey_enable_callback_rerouting(true);
	obs_hotkey_set_callback_routing_func(RouteHotkey, nullptr);

	signal_handler_t *global = obs_get_signal_handler();
	if (global) {
		signal_handler_connect_global(global, OnGlobalSignal, nullptr);
		obs_enum_sources(ConnectExistingSource, nullptr);
	}

	g_installed.store(true);
	obs_log(LOG_INFO, "hotkey callback routing installed (effect confirmation is active)");
}

void Shutdown()
{
	if (!g_installed.load())
		return;

	g_shutting_down.store(true);
	g_pending.store(false);

	signal_handler_t *global = obs_get_signal_handler();
	if (global)
		signal_handler_disconnect_global(global, OnGlobalSignal, nullptr);

	obs_log(LOG_INFO, "hotkey callback routing shutting down");
}

void NotifyFrontendEvent(enum obs_frontend_event event)
{
	if (g_shutting_down.load(std::memory_order_relaxed))
		return;

	switch (event) {
	case OBS_FRONTEND_EVENT_SCENE_CHANGED:
		NotifyEffectObserved("scene changed");
		break;
	case OBS_FRONTEND_EVENT_PREVIEW_SCENE_CHANGED:
		NotifyEffectObserved("preview scene changed");
		break;
	case OBS_FRONTEND_EVENT_STUDIO_MODE_ENABLED:
	case OBS_FRONTEND_EVENT_STUDIO_MODE_DISABLED:
		NotifyEffectObserved("studio mode toggled");
		break;
	case OBS_FRONTEND_EVENT_TRANSITION_STOPPED:
		NotifyEffectObserved("transition finished");
		break;
	case OBS_FRONTEND_EVENT_TRANSITION_CHANGED:
		NotifyEffectObserved("transition changed");
		break;
	case OBS_FRONTEND_EVENT_SCREENSHOT_TAKEN:
		NotifyEffectObserved("screenshot taken");
		break;
	case OBS_FRONTEND_EVENT_SCENE_COLLECTION_CHANGED:
		NotifyEffectObserved("scene collection changed");
		break;
	case OBS_FRONTEND_EVENT_PROFILE_CHANGED:
		NotifyEffectObserved("profile changed");
		break;

	case OBS_FRONTEND_EVENT_RECORDING_STARTED:
		if (!g_recording_active) {
			g_recording_active = true;
			NotifyEffectObserved("recording started");
		}
		break;
	case OBS_FRONTEND_EVENT_RECORDING_STOPPED:
		/* A failed start also ends in STOPPED, but g_recording_active is
		 * still false then, so it stays silent. */
		if (g_recording_active) {
			g_recording_active = false;
			NotifyEffectObserved("recording stopped");
		}
		break;
	case OBS_FRONTEND_EVENT_RECORDING_PAUSED:
	case OBS_FRONTEND_EVENT_RECORDING_UNPAUSED:
		NotifyEffectObserved("recording pause toggled");
		break;

	case OBS_FRONTEND_EVENT_STREAMING_STARTED:
		if (!g_streaming_active) {
			g_streaming_active = true;
			NotifyEffectObserved("streaming started");
		}
		break;
	case OBS_FRONTEND_EVENT_STREAMING_STOPPED:
		if (g_streaming_active) {
			g_streaming_active = false;
			NotifyEffectObserved("streaming stopped");
		}
		break;

	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STARTED:
		if (!g_replay_active) {
			g_replay_active = true;
			NotifyEffectObserved("replay buffer started");
		}
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_STOPPED:
		if (g_replay_active) {
			g_replay_active = false;
			NotifyEffectObserved("replay buffer stopped");
		}
		break;
	case OBS_FRONTEND_EVENT_REPLAY_BUFFER_SAVED:
		NotifyEffectObserved("replay buffer saved");
		break;

	case OBS_FRONTEND_EVENT_VIRTUALCAM_STARTED:
		if (!g_vcam_active) {
			g_vcam_active = true;
			NotifyEffectObserved("virtual camera started");
		}
		break;
	case OBS_FRONTEND_EVENT_VIRTUALCAM_STOPPED:
		if (g_vcam_active) {
			g_vcam_active = false;
			NotifyEffectObserved("virtual camera stopped");
		}
		break;

	default:
		break;
	}
}

bool IsInstalled()
{
	return g_installed.load();
}

} // namespace HotkeyRouter
