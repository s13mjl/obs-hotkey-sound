/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#pragma once

#include <string>

namespace SoundPlayer {

/* Plays a WAV file asynchronously. Returns false when playback could not start. */
bool PlayFile(const std::string &path);

/* Stops any sound started by PlayFile(). */
void Stop();

} // namespace SoundPlayer
