/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include "sound-player.h"

#ifdef _WIN32

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <mmsystem.h>

namespace {

std::wstring Utf8ToWide(const std::string &text)
{
	if (text.empty())
		return {};

	const int length = MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), nullptr, 0);
	if (length <= 0)
		return {};

	std::wstring wide(static_cast<size_t>(length), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.c_str(), static_cast<int>(text.size()), wide.data(), length);
	return wide;
}

} // namespace

namespace SoundPlayer {

bool PlayFile(const std::string &path)
{
	if (path.empty())
		return false;

	const std::wstring wide_path = Utf8ToWide(path);
	if (wide_path.empty())
		return false;

	return PlaySoundW(wide_path.c_str(), nullptr, SND_FILENAME | SND_ASYNC | SND_NODEFAULT) != FALSE;
}

void Stop()
{
	PlaySoundW(nullptr, nullptr, 0);
}

} // namespace SoundPlayer

#else

#include <QApplication>

namespace SoundPlayer {

bool PlayFile(const std::string &path)
{
	if (path.empty())
		return false;
	QApplication::beep();
	return true;
}

void Stop() {}

} // namespace SoundPlayer

#endif
