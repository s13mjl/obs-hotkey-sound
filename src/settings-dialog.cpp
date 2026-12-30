/*
Hotkey Sound Feedback for OBS
Copyright (C) 2026 obs-hotkey-sound contributors

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.
*/

#include "settings-dialog.h"

#include "settings.h"
#include "sound-player.h"

#include <obs-frontend-api.h>
#include <obs-module.h>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>
#include <QWidget>

namespace {

QString FromUtf8(const std::string &text)
{
	return QString::fromUtf8(text.c_str());
}

std::string ToUtf8(const QString &text)
{
	const QByteArray bytes = text.toUtf8();
	return std::string(bytes.constData(), static_cast<size_t>(bytes.size()));
}

class HotkeySoundDialog : public QDialog {
public:
	explicit HotkeySoundDialog(QWidget *parent) : QDialog(parent)
	{
		setWindowTitle(obs_module_text("DialogTitle"));
		setMinimumWidth(520);

		auto *layout = new QVBoxLayout(this);

		enabled_box_ = new QCheckBox(obs_module_text("EnableCheckbox"), this);
		layout->addWidget(enabled_box_);

		confirm_box_ = new QCheckBox(obs_module_text("ConfirmCheckbox"), this);
		layout->addWidget(confirm_box_);

		auto *confirm_hint = new QLabel(obs_module_text("ConfirmHintLabel"), this);
		confirm_hint->setWordWrap(true);
		layout->addWidget(confirm_hint);

		auto *sound_label = new QLabel(obs_module_text("SoundFileLabel"), this);
		layout->addWidget(sound_label);

		auto *file_row = new QHBoxLayout();
		path_edit_ = new QLineEdit(this);
		path_edit_->setPlaceholderText(obs_module_text("SoundFilePlaceholder"));
		path_edit_->setClearButtonEnabled(true);
		file_row->addWidget(path_edit_, 1);

		auto *browse_button = new QPushButton(obs_module_text("BrowseButton"), this);
		file_row->addWidget(browse_button);
		layout->addLayout(file_row);

		auto *hint = new QLabel(obs_module_text("HintLabel"), this);
		hint->setWordWrap(true);
		layout->addWidget(hint);

		auto *bottom_row = new QHBoxLayout();
		auto *test_button = new QPushButton(obs_module_text("TestButton"), this);
		bottom_row->addWidget(test_button);
		bottom_row->addStretch(1);

		auto *button_box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
		bottom_row->addWidget(button_box);
		layout->addLayout(bottom_row);

		const PluginSettings current = SettingsStore::Instance().Snapshot();
		enabled_box_->setChecked(current.enabled);
		confirm_box_->setChecked(current.require_effect);
		path_edit_->setText(FromUtf8(current.sound_path));

		connect(browse_button, &QPushButton::clicked, this, [this]() {
			QString start_dir;
			const QString current_path = path_edit_->text().trimmed();
			if (!current_path.isEmpty())
				start_dir = QFileInfo(current_path).absolutePath();

			const QString file = QFileDialog::getOpenFileName(
				this, obs_module_text("ChooseSoundTitle"), start_dir,
				QStringLiteral("WAV (*.wav);;All files (*.*)"));
			if (!file.isEmpty())
				path_edit_->setText(file);
		});

		connect(test_button, &QPushButton::clicked, this, [this]() {
			const std::string configured = ToUtf8(path_edit_->text().trimmed());
			const std::string path = SettingsStore::Instance().ResolveSoundPath(configured);
			if (!path.empty())
				SoundPlayer::PlayFile(path);
		});

		connect(button_box, &QDialogButtonBox::accepted, this, &QDialog::accept);
		connect(button_box, &QDialogButtonBox::rejected, this, &QDialog::reject);
	}

	bool IsEnabled() const { return enabled_box_->isChecked(); }

	bool RequireEffect() const { return confirm_box_->isChecked(); }

	std::string SoundPath() const { return ToUtf8(path_edit_->text().trimmed()); }

private:
	QCheckBox *enabled_box_ = nullptr;
	QCheckBox *confirm_box_ = nullptr;
	QLineEdit *path_edit_ = nullptr;
};

} // namespace

namespace SettingsDialog {

void Show()
{
	QWidget *parent = static_cast<QWidget *>(obs_frontend_get_main_window());
	HotkeySoundDialog dialog(parent);
	if (dialog.exec() != QDialog::Accepted)
		return;

	SettingsStore::Instance().Update(dialog.IsEnabled(), dialog.RequireEffect(), dialog.SoundPath());
}

} // namespace SettingsDialog
