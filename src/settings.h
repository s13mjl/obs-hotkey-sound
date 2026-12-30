/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <mutex>
#include <string>

struct PluginSettings {
	bool enabled = true;
	/* true: play the cue only after OBS reports a matching state change;
	 * false: play the cue as soon as the hotkey is pressed. */
	bool require_effect = true;
	std::string sound_path; /* empty = use the bundled beep.wav */
};

class SettingsStore {
public:
	static SettingsStore &Instance();

	/* Must be called from obs_module_load(): caches plugin paths and loads config. */
	void Init();
	void Load();
	void Save() const;

	PluginSettings Snapshot() const;
	void Update(bool enabled, bool require_effect, const std::string &sound_path);

	/* Empty configured_path resolves to the bundled beep.wav. */
	std::string ResolveSoundPath(const std::string &configured_path) const;

private:
	SettingsStore() = default;
	SettingsStore(const SettingsStore &) = delete;
	SettingsStore &operator=(const SettingsStore &) = delete;

	mutable std::mutex mutex_;
	PluginSettings settings_;
	std::string config_path_;
	std::string default_sound_path_;
};
