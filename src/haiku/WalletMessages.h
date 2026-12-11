/*
 * Copyright 2026, Andrea Bernardi.
 * Copyright 2026, SkeiWallet contributors. All rights reserved.
 * Distributed under the terms of the MIT License.
 */
#ifndef WALLET_MESSAGES_H
#define WALLET_MESSAGES_H


#include <SupportDefs.h>


static const char* const kAppSignature = "application/x-vnd.SkeiWallet";


enum {
	// wallet-core results, notifications and transport state (to App)
	kMsgWalletResult			= 'wres',
	kMsgWalletNotification		= 'wnot',
	kMsgWalletClosed			= 'wcls',

	// user actions (to App)
	kMsgOpenUri					= 'ouri',
		// "uri" string
	kMsgShowOpenUriWindow		= 'souw',
	kMsgPasteUri				= 'puri',
	kMsgRefresh					= 'rfsh',
	kMsgReconnect				= 'rcon',
		// the user asked to connect again
	kMsgConnectRetry			= 'crty',
	kMsgConfirmPay				= 'cpay',
	kMsgPayTemplate				= 'ptpl',
		// "uri", "amount", "summary": from PayTemplateWindow; empty
		// strings for what the merchant fixed
	kMsgWithdrawalAmount		= 'wdam',
		// "transactionId", "exchange", "amount", "wireFee": from
		// WithdrawAmountWindow
	kMsgConfirmWithdrawal		= 'cwdr',
	kMsgAcceptTos				= 'atos',
	kMsgConfirmPeerPushCredit	= 'cppc',
	kMsgCancelTransaction		= 'cntx',
		// "transactionId": the user declined; abort or forget it
	kMsgAbortTransaction		= 'abtx',
	kMsgDeleteTransaction		= 'dltx',
		// "transactionId"
	kMsgDeleteConfirmed			= 'dlok',
	kMsgReloadPayDetails		= 'rlpd',
	kMsgShowSendWindow			= 'sndw',
	kMsgSendMoney				= 'sndm',
		// "amount", "summary" string, "days" int32: from SendWindow
	kMsgConfirmSend				= 'csnd',
		// "amount", "summary" string, "expiration" int64
	kMsgReloadSendLink			= 'rlsl',
		// "transactionId", "attempt", "asking" bool: waiting for the link
		// of money sent or asked for
	kMsgShowRequestWindow		= 'rqsw',
	kMsgRequestMoney			= 'rqmn',
		// "amount", "summary" string, "days" int32: from SendWindow
	kMsgConfirmRequest			= 'crqm',
		// "amount", "summary" string, "expiration" int64
	kMsgConfirmPeerPullDebit	= 'cpld',
		// "transactionId": pay what someone asked for
	kMsgShowDepositWindow		= 'depw',
	kMsgDepositMoney			= 'depm',
		// "payto", "amount", "holder", "currency" string: from
		// DepositWindow; "remember" bool, "replaceId" string: remember the
		// account once the transfer has started
	kMsgConfirmDeposit			= 'cdep',
	kMsgAskMaxAmount			= 'amax',
		// "kind" ("deposit" or "send"), "currency", "payto" (deposit,
		// may be empty), "window" messenger: the most that can go; the
		// answer is kMsgMaxAmount to that window
	kMsgMaxAmount				= 'mxam',
		// "amount" (wire form) or "error" string
	kMsgShowBankAccountsWindow	= 'sbaw',
	kMsgShowSpendingWindow		= 'sspw',
	kMsgShowSettingsWindow		= 'sstw',
	kMsgSettingsChanged			= 'stch',
		// the AppSettings fields (Settings.h)
	kMsgBackUpNow				= 'bkno',
		// an automatic backup now, from the Settings window
	kMsgBackupStatus			= 'bkst',
		// "text": the last automatic backup, to the Settings window
	kMsgAutoBackup				= 'bkat',
		// time for an automatic backup
	kMsgWithdrawalExchangeChosen = 'wxch',
		// "exchange": for the withdrawal in App::fPendingWithdrawal
	kMsgHistoryScope			= 'hisc',
		// "whole" bool: list the whole history (a search is on) or the
		// latest transactions
	kMsgExportHistory			= 'exhi',
	kMsgExportPathChosen		= 'expc',
		// "directory" ref, "name"
	kMsgForgetBankAccount		= 'fgba',
		// "id"
	kMsgShowExchangesWindow		= 'exsw',
	kMsgAddExchange				= 'exad',
		// "exchange": base URL typed by the user
	kMsgShowExchangeTos			= 'exts',
		// "exchange"
	kMsgAcceptExchangeTos		= 'exat',
		// "exchange", "etag"
	kMsgRemoveExchange			= 'exrm',
		// "exchange"; with "purge" true the coins go too
	kMsgPurgeConfirmed			= 'expk',
		// "exchange", "which": answer to the warning about the coins
	kMsgBackUpWallet			= 'bkup',
	kMsgBackUpPathChosen		= 'bkch',
		// from the save panel: "directory" ref, "name" string
	kMsgRestoreWallet			= 'rstr',
	kMsgRestorePathChosen		= 'rsch',
		// from the open panel: "refs"
	kMsgRestoreConfirmed		= 'rsok',
		// "path", "which": answer to the warning
	kMsgShowWithdrawWindow		= 'wdsw',
	kMsgWithdrawManually		= 'wdmn',
		// "exchange", "amount": from WithdrawWindow
	kMsgConfirmManualWithdrawal	= 'cmwd',
		// "exchange", "amount"
	kMsgCheckRefund				= 'ckrf',
		// "transactionId" of a payment
	kMsgFlowCancelled			= 'fcnl',
		// a confirmation that had nothing to undo was declined
		// "transactionId", "status", "attempt" int32: the order is still
		// being fetched from the merchant

	// model updates (to MainWindow)
	kMsgBalancesUpdated			= 'bupd',
		// "result" string: getBalances JSON result
	kMsgTransactionsUpdated		= 'tupd',
		// "result" string: getTransactionsV2 JSON result
	kMsgSetStatus				= 'stat',
		// "text" string: what SkeiWallet is doing right now, or empty
	kMsgSetConnection			= 'scon',
		// "state" int32 (connection_state), "text" string; optional
		// "noticeTitle", "noticeText", "noticeHint": what the window shows
		// in place of the history while not connected
	kMsgExchangesUpdated		= 'exup',
		// "result" string: listExchanges JSON result (to ExchangesWindow)
	kMsgBankAccountsUpdated		= 'baup',
		// "result" string: listBankAccounts JSON result (to
		// BankAccountsWindow)
	kMsgSpendingUpdated			= 'spup'
		// "result" string: getTransactionsV2 JSON result with refreshes,
		// "currency" strings: those of the balances, or "error" bool (to
		// SpendingWindow)
};


// Value of the "request" field of kMsgWalletResult: which step of which
// flow a wallet-core answer belongs to.
enum wallet_request {
	kRequestInit = 1,
	kRequestBalances,
	kRequestTransactions,
	kRequestPreparePay,
	kRequestPayDetails,
	kRequestPayChoices,
	kRequestConfirmPay,
	kRequestPrepareWithdrawal,
	kRequestWithdrawalTos,
	kRequestAcceptTos,
	kRequestConfirmWithdrawal,
	kRequestPreparePushCredit,
	kRequestConfirmPushCredit,
	kRequestRefund,
	kRequestAddExchange,
	kRequestCancelLookup,
	kRequestCancel,
	kRequestDelete,
	kRequestCheckSend,
	kRequestInitiateSend,
	kRequestSendLink,
	kRequestWireTypes,
	kRequestCheckDeposit,
	kRequestCreateDeposit,
	kRequestCheckRequest,
	kRequestInitiateRequest,
	kRequestPreparePullDebit,
	kRequestConfirmPullDebit,
	kRequestExchanges,
	kRequestAddExchangeUrl,
	kRequestExchangeTos,
	kRequestAcceptExchangeTos,
	kRequestDeleteExchange,
	kRequestExportDb,
	kRequestImportDb,
	kRequestCheckRefund,
	kRequestWithdrawExchanges,
	kRequestManualDetails,
	kRequestAcceptManual,
	kRequestBankTransfer,
	kRequestCheckTemplate,
	kRequestWithdrawExchange,
	kRequestDepositAccounts,
	kRequestMaxAmount,
	kRequestAddBankAccount,
	kRequestBankAccounts,
	kRequestForgetBankAccount,
	kRequestSpending,
	kRequestAutoBackup,
	kRequestFinished,
	kRequestExportHistory
};


#endif	// WALLET_MESSAGES_H
