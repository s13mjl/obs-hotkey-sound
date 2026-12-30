/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include "settings.h"

#include <obs-module.h>
#include <plugin-support.h>
#include <util/platform.h>

namespace {

std::string DirName(const std::string &path)
{
	const size_t pos = path.find_last_of("/\\");
	if (pos == std::string::npos)
		return {};
	return path.substr(0, pos);
}

} // namespace

SettingsStore &SettingsStore::Instance()
{
	static SettingsStore instance;
	return instance;
}

void SettingsStore::Init()
{
	{
		std::lock_guard<std::mutex> lock(mutex_);

		if (config_path_.empty()) {
			char *path = obs_module_config_path("config.json");
			if (path) {
				config_path_ = path;
				bfree(path);
			}
		}

		if (default_sound_path_.empty()) {
			char *path = obs_module_file("beep.wav");
			if (path) {
				/* obs_module_file() may return a path relative to the
				 * OBS working directory; make it absolute so playback
				 * does not depend on the current directory. */
				char *abs = os_get_abs_path_ptr(path);
				default_sound_path_ = abs ? abs : path;
				bfree(abs);
				bfree(path);
			}
		}
	}

	if (config_path_.empty())
		obs_log(LOG_WARNING, "plugin config path is unavailable, settings will not persist");
	if (default_sound_path_.empty())
		obs_log(LOG_WARNING, "bundled beep.wav was not found in the plugin data directory");

	Load();
}

void SettingsStore::Load()
{
	std::string path;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		path = config_path_;
	}
	if (path.empty())
		return;

	obs_data_t *data = obs_data_create_from_json_file(path.c_str());
	if (!data)
		return;

	PluginSettings loaded;
	if (obs_data_has_user_value(data, "enabled"))
		loaded.enabled = obs_data_get_bool(data, "enabled");
	if (obs_data_has_user_value(data, "require_effect"))
		loaded.require_effect = obs_data_get_bool(data, "require_effect");

	const char *sound_path = obs_data_get_string(data, "sound_path");
	if (sound_path && *sound_path)
		loaded.sound_path = sound_path;

	obs_data_release(data);

	std::lock_guard<std::mutex> lock(mutex_);
	settings_ = loaded;
}

void SettingsStore::Save() const
{
	PluginSettings snapshot;
	std::string path;
	{
		std::lock_guard<std::mutex> lock(mutex_);
		snapshot = settings_;
		path = config_path_;
	}
	if (path.empty())
		return;

	const std::string dir = DirName(path);
	if (!dir.empty())
		os_mkdirs(dir.c_str());

	obs_data_t *data = obs_data_create();
	obs_data_set_bool(data, "enabled", snapshot.enabled);
	obs_data_set_bool(data, "require_effect", snapshot.require_effect);
	obs_data_set_string(data, "sound_path", snapshot.sound_path.c_str());

	const bool ok = obs_data_save_json_safe(data, path.c_str(), "tmp", "bak");
	obs_data_release(data);

	if (!ok)
		obs_log(LOG_WARNING, "failed to save settings to %s", path.c_str());
}

PluginSettings SettingsStore::Snapshot() const
{
	std::lock_guard<std::mutex> lock(mutex_);
	return settings_;
}

void SettingsStore::Update(bool enabled, bool require_effect, const std::string &sound_path)
{
	{
		std::lock_guard<std::mutex> lock(mutex_);
		settings_.enabled = enabled;
		settings_.require_effect = require_effect;
		settings_.sound_path = sound_path;
	}
	Save();
}

std::string SettingsStore::ResolveSoundPath(const std::string &configured_path) const
{
	if (!configured_path.empty())
		return configured_path;

	std::lock_guard<std::mutex> lock(mutex_);
	return default_sound_path_;
}
