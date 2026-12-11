/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */


#include "SettingsWindow.h"

#include <Button.h>
#include <Catalog.h>
#include <CheckBox.h>
#include <Directory.h>
#include <Entry.h>
#include <FilePanel.h>
#include <LayoutBuilder.h>
#include <Path.h>
#include <Roster.h>
#include <SeparatorView.h>
#include <StringView.h>
#include <TextControl.h>

#include <stdlib.h>

#include "WalletMessages.h"
#include "WrappedText.h"


#undef B_TRANSLATION_CONTEXT
#define B_TRANSLATION_CONTEXT "SettingsWindow"


static const uint32 kMsgAutoBackupToggled = 'sabt';
static const uint32 kMsgFolderEdited = 'sfed';
static const uint32 kMsgChooseFolder = 'scfo';
static const uint32 kMsgFolderChosen = 'sfch';
static const uint32 kMsgKeepEdited = 'sked';
static const uint32 kMsgOpenFolder = 'sofo';
static const uint32 kMsgNotificationsToggled = 'snot';
static const float kTextWidth = 34;
	// in ems


static BView*
Heading(const char* text)
{
	BStringView* view = new BStringView(NULL, text);
	view->SetFont(be_bold_font);
	return view;
}


SettingsWindow::SettingsWindow(const BMessenger& target,
	const AppSettings& settings)
	:
	BWindow(BRect(0, 0, 100, 100), B_TRANSLATE("Settings"), B_TITLED_WINDOW,
		B_NOT_ZOOMABLE | B_NOT_V_RESIZABLE | B_AUTO_UPDATE_SIZE_LIMITS
			| B_CLOSE_ON_ESCAPE),
	fTarget(target),
	fSettings(settings),
	fFolderPanel(NULL)
{
	fAutoBackupBox = new BCheckBox("autoBackup",
		B_TRANSLATE("Back up the wallet automatically when money moves"),
		new BMessage(kMsgAutoBackupToggled));
	fAutoBackupBox->SetValue(fSettings.autoBackup
		? B_CONTROL_ON : B_CONTROL_OFF);
	BView* backupText = CreateWrappedText(B_TRANSLATE("A backup is made "
		"shortly after money arrives or leaves, so that a damaged or lost "
		"wallet can be restored with Restore from a backup… in the Wallet "
		"menu. The backups contain the coins: keep the folder private."),
		kTextWidth, false);

	fFolderControl = new BTextControl("folder", B_TRANSLATE("Folder:"),
		fSettings.backupFolder.String(), new BMessage(kMsgFolderEdited));
	BButton* chooseButton = new BButton("choose", B_TRANSLATE("Choose…"),
		new BMessage(kMsgChooseFolder));
	BString keep;
	keep << fSettings.backupKeep;
	fKeepControl = new BTextControl("keep",
		B_TRANSLATE("Backups to keep:"), keep.String(),
		new BMessage(kMsgKeepEdited));
	fKeepControl->SetExplicitMaxSize(BSize(
		be_plain_font->StringWidth("m") * 4, B_SIZE_UNSET));
	for (uint32 c = 0; c < 256; c++) {
		if (c < '0' || c > '9')
			fKeepControl->TextView()->DisallowChar(c);
	}
	fKeepControl->TextView()->SetMaxBytes(3);

	fBackupStatusView = new BStringView("status", "");
	fBackupStatusView->SetExplicitMaxSize(BSize(B_SIZE_UNLIMITED,
		B_SIZE_UNSET));
	BButton* openButton = new BButton("open", B_TRANSLATE("Open folder"),
		new BMessage(kMsgOpenFolder));
	BButton* nowButton = new BButton("now", B_TRANSLATE("Back up now"),
		new BMessage(kMsgBackUpNow));

	fNotificationsBox = new BCheckBox("notifications",
		B_TRANSLATE("Show a notification when money arrives, a transfer "
			"completes or a transaction fails"),
		new BMessage(kMsgNotificationsToggled));
	fNotificationsBox->SetValue(fSettings.notifications
		? B_CONTROL_ON : B_CONTROL_OFF);

	BLayoutBuilder::Group<>(this, B_VERTICAL, B_USE_DEFAULT_SPACING)
		.SetInsets(B_USE_WINDOW_INSETS)
		.Add(Heading(B_TRANSLATE("Backups")))
		.Add(fAutoBackupBox)
		.Add(backupText)
		.AddGrid(B_USE_SMALL_SPACING, B_USE_SMALL_SPACING)
			.Add(fFolderControl->CreateLabelLayoutItem(), 0, 0)
			.Add(fFolderControl->CreateTextViewLayoutItem(), 1, 0)
			.Add(chooseButton, 2, 0)
			.Add(fKeepControl->CreateLabelLayoutItem(), 0, 1)
			.AddGroup(B_HORIZONTAL, 0, 1, 1)
				.Add(fKeepControl->CreateTextViewLayoutItem())
				.AddGlue()
			.End()
			.SetColumnWeight(1, 1)
		.End()
		.AddGroup(B_HORIZONTAL)
			.Add(fBackupStatusView)
			.AddGlue()
			.Add(openButton)
			.Add(nowButton)
		.End()
		.Add(new BSeparatorView(B_HORIZONTAL))
		.Add(Heading(B_TRANSLATE("Notifications")))
		.Add(fNotificationsBox);

	_UpdateEnabled();
	ResizeToPreferred();
	CenterOnScreen();
}


SettingsWindow::~SettingsWindow()
{
	delete fFolderPanel;
}


void
SettingsWindow::MessageReceived(BMessage* message)
{
	switch (message->what) {
		case kMsgAutoBackupToggled:
			fSettings.autoBackup = fAutoBackupBox->Value() == B_CONTROL_ON;
			_UpdateEnabled();
			_Apply();
			break;

		case kMsgNotificationsToggled:
			fSettings.notifications
				= fNotificationsBox->Value() == B_CONTROL_ON;
			_Apply();
			break;

		case kMsgFolderEdited:
		{
			BString folder(fFolderControl->Text());
			folder.Trim();
			if (folder.IsEmpty() || folder[0] != '/')
				folder = AppSettings::DefaultBackupFolder();
			fFolderControl->SetText(folder.String());
			fSettings.backupFolder = folder;
			_Apply();
			break;
		}

		case kMsgKeepEdited:
		{
			int32 keep = atoi(fKeepControl->Text());
			if (keep < kMinBackupKeep)
				keep = kMinBackupKeep;
			if (keep > kMaxBackupKeep)
				keep = kMaxBackupKeep;
			BString text;
			text << keep;
			fKeepControl->SetText(text.String());
			fSettings.backupKeep = keep;
			_Apply();
			break;
		}

		case kMsgChooseFolder:
		{
			if (fFolderPanel == NULL) {
				BMessenger self(this);
				BMessage chosen(kMsgFolderChosen);
				fFolderPanel = new BFilePanel(B_OPEN_PANEL, &self, NULL,
					B_DIRECTORY_NODE, false, &chosen);
				fFolderPanel->Window()->SetTitle(
					B_TRANSLATE("Folder for the backups"));
			}
			create_directory(fSettings.backupFolder.String(), 0700);
			fFolderPanel->SetPanelDirectory(fSettings.backupFolder.String());
			fFolderPanel->Show();
			break;
		}

		case kMsgFolderChosen:
		{
			entry_ref ref;
			if (message->FindRef("refs", &ref) != B_OK)
				break;
			BPath path(&ref);
			fSettings.backupFolder = path.Path();
			fFolderControl->SetText(path.Path());
			_Apply();
			break;
		}

		case kMsgOpenFolder:
		{
			create_directory(fSettings.backupFolder.String(), 0700);
			entry_ref ref;
			if (get_ref_for_path(fSettings.backupFolder.String(), &ref)
					== B_OK) {
				be_roster->Launch(&ref);
			}
			break;
		}

		case kMsgBackUpNow:
			fTarget.SendMessage(message);
			break;

		case kMsgBackupStatus:
			fBackupStatusView->SetText(message->GetString("text", ""));
			break;

		default:
			BWindow::MessageReceived(message);
			break;
	}
}


void
SettingsWindow::_Apply()
{
	BMessage changed(kMsgSettingsChanged);
	fSettings.Archive(changed);
	changed.what = kMsgSettingsChanged;
	fTarget.SendMessage(&changed);
}


void
SettingsWindow::_UpdateEnabled()
{
	bool enabled = fSettings.autoBackup;
	fFolderControl->SetEnabled(enabled);
	fKeepControl->SetEnabled(enabled);
}
