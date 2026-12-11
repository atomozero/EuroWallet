/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef APP_H
#define APP_H


#include <Application.h>
#include <Messenger.h>
#include <String.h>
#include <StringList.h>

#include <vector>

#include "Notifications.h"
#include "Settings.h"
#include "WalletClient.h"
#include "WalletFiles.h"
#include "WalletModels.h"
#include "WalletService.h"


class BFilePanel;
class MainWindow;


// Owns the wallet-core connection and drives every user flow. All wallet
// answers arrive here as kMsgWalletResult messages (see ResultForwarder),
// so the flows run on the application looper only.
class App : public BApplication {
public:
								App();
	virtual						~App();

	virtual	void				ReadyToRun();
	virtual	void				ArgvReceived(int32 argc, char** argv);
	virtual	void				MessageReceived(BMessage* message);
	virtual	void				AboutRequested();
	virtual	bool				QuitRequested();

private:
			// userRequest: Reconnect was clicked, so try everything again
			void				_Connect(bool userRequest);
			void				_ScheduleConnectRetry(bigtime_t delay);
			void				_Refresh(int parts = kRefreshEverything);
			void				_HandleNotification(const BMessage* message);
			void				_Announce(const BMessage* context,
									const JsonValue& result);
			void				_ScheduleRefresh();
			void				_OpenUri(const BString& uri);
			void				_PasteUri();
			void				_SetStatus(const char* text);
			void				_SetConnection(int32 state, const char* text,
									const char* noticeTitle = NULL,
									const char* noticeText = NULL,
									const char* noticeHint = NULL);
			void				_ShowError(const char* title,
									const BMessage* result,
									const char* explanation = NULL);
			void				_ShowInfo(const char* title, const char* text);

			// sends a wallet-core request whose answer comes back as
			// kMsgWalletResult with "request" = request plus "context"
			WalletClient::ResultHandler _Reply(int32 request,
									const BMessage* context = NULL);

			void				_HandleResult(BMessage* message);
			void				_HandleInit(const JsonValue& result);
			void				_HandlePayDetails(const BMessage* message,
									const JsonValue& transaction,
									const JsonValue& choices);
			void				_HandlePrepareWithdrawal(const JsonValue& result);
			void				_CheckWithdrawalTos(const BMessage& context);
			void				_HandleWithdrawalTos(BMessage* message,
									const JsonValue& result);
			void				_AskConfirmWithdrawal(const BMessage* context);
			void				_HandleWithdrawExchanges(
									const BMessage* message,
									const JsonValue& result);
			void				_HandleCheckTemplate(const BMessage* message,
									const JsonValue& result);
			void				_CheckManualWithdrawal(
									const BMessage* context);
			void				_AskConfirmManualWithdrawal(
									const BMessage* context,
									const JsonValue& result);
			void				_HandlePreparePushCredit(const JsonValue& result);

			// The user declined: abort the transaction if it is still
			// running, otherwise drop it from the history.
			void				_CancelTransaction(const char* transactionId);
			void				_HandleCancelLookup(const JsonValue& transaction);
			void				_AskDeleteTransaction(const char* transactionId);

			// sending money and transfers to a bank account
			bool				_FundedBalances(std::vector<Balance>& _balances);
			void				_ShowSendWindow();
			void				_HandleCheckSend(const BMessage* context,
									const JsonValue& result);
			void				_HandleSendLink(const BMessage* message,
									const JsonValue& transaction);
			void				_ShowRequestWindow();
			void				_HandleCheckRequest(const BMessage* context,
									const JsonValue& result);
			void				_HandlePreparePullDebit(
									const JsonValue& result);
			void				_ShowBackUpPanel();
			void				_ShowRestorePanel();
			void				_AskRestore(const char* path);
			void				_AskWithdrawalExchange(
									const BankWithdrawal& withdrawal);
			void				_ContinueBankWithdrawal(
									const BankWithdrawal& withdrawal);
			void				_AskPayChoice(const PaymentOffer& offer,
									const BString& merchant);
			void				_ShowExportPanel();
			void				_WriteHistory(const BMessage* context,
									const JsonValue& result);
			void				_RestoreByReplacing(const char* path);
			void				_UndoRestore(const char* reason);
			void				_ShowExchangesWindow();
			void				_RefreshExchanges();
			void				_HandleExchangeTos(const BMessage* context,
									const JsonValue& result);
			void				_AskPurgeExchange(const char* exchange);
			BString				_PreferredLanguage() const;
			void				_ShowDepositWindow();
			void				_HandleWireTypes(const BMessage* context,
									const JsonValue& result);
			void				_ShowDepositWindow(const BMessage* context,
									const JsonValue& accounts);
			void				_ShowBankAccountsWindow();
			void				_RefreshBankAccounts();
			void				_ShowSpendingWindow();
			void				_RefreshSpending();

			void				_ShowSettingsWindow();
			void				_ScheduleAutoBackup(bigtime_t delay);
			void				_AutoBackup(bool asked);
			void				_AutoBackupDone(const JsonValue& result);
			BString				_LastAutoBackupText(time_t* _when = NULL);
			void				_AnswerWindow(const BMessage* context,
									BMessage& answer);
			void				_HandleCheckDeposit(const BMessage* context,
									const JsonValue& result);

private:
			MainWindow*			fWindow;
			WalletClient		fClient;
			BString				fSocketPath;
			bool				fSocketChosen;
				// TALER_WALLET_CONNECTION names the service to use
			BString				fDatabasePath;
				// of the built-in wallet-core
			bool				fEmbedded;
			bool				fReady;
			bool				fInitPending;
				// initWallet sent, no answer yet
			bool				fRefreshScheduled;
			BStringList			fPendingUris;

			BankWithdrawal		fPendingWithdrawal;
				// while the user chooses its exchange
			std::vector<Balance> fBalances;
				// from the last refresh
			int32				fHistoryCount;
				// transactions listed by the last refresh, -1 if unknown
			bool				fWholeHistory;
				// the main window searches: list all, not the latest
			int					fRefreshParts;
				// what the notifications since the last refresh changed
			AppSettings			fSettings;
			BMessenger			fSettingsWindow;
			bool				fAutoBackupScheduled;
			bool				fAutoBackupRunning;
			BMessenger			fExchangesWindow;
			BMessenger			fBankAccountsWindow;
			BMessenger			fSpendingWindow;
			BString				fSpendingResult;
				// the history last sent to it
			BFilePanel*			fBackUpPanel;
			BFilePanel*			fRestorePanel;
			BFilePanel*			fExportPanel;
			DatabaseSwap		fRestoreSwap;
			bool				fRestoreSwapped;
				// the database was replaced by a backup and wallet-core
				// has not opened it yet

			WalletService		fService;
			int32				fServiceStarts;
			int32				fConnectAttempts;
			bool				fRetryScheduled;
};


#endif	// APP_H
