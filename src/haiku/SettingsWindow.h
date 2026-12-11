/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef SETTINGS_WINDOW_H
#define SETTINGS_WINDOW_H


#include <Messenger.h>
#include <Window.h>

#include "Settings.h"


class BCheckBox;
class BFilePanel;
class BStringView;
class BTextControl;


// Automatic backups and desktop notifications. Every change applies at
// once: the application gets kMsgSettingsChanged.
class SettingsWindow : public BWindow {
public:
								SettingsWindow(const BMessenger& target,
									const AppSettings& settings);
	virtual						~SettingsWindow();

	virtual	void				MessageReceived(BMessage* message);

private:
			void				_Apply();
			void				_UpdateEnabled();

private:
			BMessenger			fTarget;
			AppSettings			fSettings;
			BCheckBox*			fAutoBackupBox;
			BTextControl*		fFolderControl;
			BTextControl*		fKeepControl;
			BStringView*		fBackupStatusView;
			BCheckBox*			fNotificationsBox;
			BFilePanel*			fFolderPanel;
};


#endif	// SETTINGS_WINDOW_H
