/**************************************************************************

	WWWC (wwwc.dll)

	httpprop.c

	Copyright (C) 1996-2026 by Ohno Tomoaki. All rights reserved.
		http://www.nakka.com/
		nakka@nakka.com

**************************************************************************/


/**************************************************************************
	Include Files
**************************************************************************/

#define _INC_OLE
#include <windows.h>
#undef  _INC_OLE
#include <commctrl.h>
#include <stdio.h>

#include "String.h"
#include "httptools.h"
#include "http.h"
#include "StrTbl.h"
#include "wwwcdll.h"
#include "resource.h"
#include "archive.h"


/**************************************************************************
	Define
**************************************************************************/

#define WM_LV_EVENT					(WM_USER + 300)		//リストビューイベント

#define MAXPROPITEM					100


/**************************************************************************
	Global Variables
**************************************************************************/

struct TPITEM *gItemInfo;
int PropRet;

struct ITEMPROP
{
	HWND hWnd;
	struct TPITEM *tpItemInfo;
};
struct ITEMPROP ItemProp[MAXPROPITEM];


extern char app_path[];
extern HINSTANCE ghinst;

extern int CheckType;
extern int TimeOut;

extern int Proxy;
extern char pServer[];
extern int pPort;
extern int pNoCache;
extern int pUsePass;
extern int ArchiveGlobal;
extern char ArchiveBrowser[];
extern char pUser[];
extern char pPass[];



/**************************************************************************
	Local Function Prototypes
**************************************************************************/

static LRESULT OptionNotifyProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static void AddItemInfo(HWND hWnd, struct TPITEM *tpItemInfo);
static struct TPITEM *GetItemInfo(HWND hWnd);
static void DeleteItemInfo(struct TPITEM *tpItemInfo);
static void DrawScrollControl(LPDRAWITEMSTRUCT lpDrawItem, UINT i);
static INT_PTR CALLBACK PropertyProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static void ReqTypeEnable(HWND hDlg);
static INT_PTR CALLBACK PropertyCheckProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static INT_PTR CALLBACK PropertyOptionProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static INT_PTR CALLBACK ProtocolPropertyCheckProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static INT_PTR CALLBACK PropertyArchiveProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);
static INT_PTR CALLBACK ProtocolPropertyArchiveProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam);


/******************************************************************************

	OptionNotifyProc

	ダイアログの通知を処理する

******************************************************************************/

static LRESULT OptionNotifyProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	PSHNOTIFY *pshn = (PSHNOTIFY FAR *) lParam;
	NMHDR *lpnmhdr = (NMHDR FAR *)&pshn->hdr;

	switch(lpnmhdr->code)
	{
	case PSN_APPLY:
		SendMessage(hDlg, WM_COMMAND, IDOK, 0);
		PropRet = 0;
		break;

	case PSN_QUERYCANCEL:
		SendMessage(hDlg, WM_COMMAND, IDPCANCEL, 0);
		break;

	case PSN_RESET:
		PropRet = -1;
		break;

	default:
		return PSNRET_NOERROR;
	}
	return PSNRET_NOERROR;
}


/******************************************************************************

	AddItemInfo

	アイテム情報リストにアイテム情報を登録

******************************************************************************/

static void AddItemInfo(HWND hWnd, struct TPITEM *tpItemInfo)
{
	int i;

	for(i = 0; i < MAXPROPITEM; i++){
		if(ItemProp[i].hWnd == NULL){
			ItemProp[i].hWnd = hWnd;
			ItemProp[i].tpItemInfo = tpItemInfo;
			break;
		}
	}
}


/******************************************************************************

	GetItemInfo

	アイテム情報リストからアイテム情報を検索

******************************************************************************/

static struct TPITEM *GetItemInfo(HWND hWnd)
{
	int i;

	for(i = 0; i < MAXPROPITEM; i++){
		if(ItemProp[i].hWnd == hWnd){
			return ItemProp[i].tpItemInfo;
		}
	}
	return NULL;
}


/******************************************************************************

	DeleteItemInfo

	アイテム情報リストからアイテム情報を削除

******************************************************************************/

static void DeleteItemInfo(struct TPITEM *tpItemInfo)
{
	int i;

	for(i = 0; i < MAXPROPITEM; i++){
		if(ItemProp[i].tpItemInfo == tpItemInfo){
			ItemProp[i].hWnd = NULL;
			ItemProp[i].tpItemInfo = NULL;
			break;
		}
	}
}


/******************************************************************************

	DrawScrollControl

	スクロールバーのボタンの描画

******************************************************************************/

static void DrawScrollControl(LPDRAWITEMSTRUCT lpDrawItem, UINT i)
{
	#define FOCUSRECT_SIZE		3

	if(lpDrawItem->itemState & ODS_DISABLED){
		//使用不能
		i |= DFCS_INACTIVE;
	}
	if(lpDrawItem->itemState & ODS_SELECTED){
		//選択
		i |= DFCS_PUSHED;
	}

	//フレームコントロールの描画
	DrawFrameControl(lpDrawItem->hDC, &(lpDrawItem->rcItem), DFC_SCROLL, i);

	//フォーカス
	if(lpDrawItem->itemState & ODS_FOCUS){
		lpDrawItem->rcItem.left += FOCUSRECT_SIZE;
		lpDrawItem->rcItem.top += FOCUSRECT_SIZE;
		lpDrawItem->rcItem.right -= FOCUSRECT_SIZE;
		lpDrawItem->rcItem.bottom -= FOCUSRECT_SIZE;
		DrawFocusRect(lpDrawItem->hDC, &(lpDrawItem->rcItem));
	}
}


/******************************************************************************

	PropertyProc

	アイテムのプロパティ設定ダイアログ

******************************************************************************/

static INT_PTR CALLBACK PropertyProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	struct TPITEM *tpItemInfo;
	char tmp[BUFSIZE];
	char *buf;
	char *p;
	int len;

	switch (uMsg)
	{
	case WM_INITDIALOG:
		AddItemInfo(GetParent(hDlg), gItemInfo);

		tpItemInfo = gItemInfo;

		/* アイテムの情報が空でない場合はアイテムの内容を表示する */
		/* タイトル */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_TITLE), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->Title != NULL) ? tpItemInfo->Title : STR_NEWITEMNAME));

		/* チェックするURL */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_URL), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->CheckURL != NULL) ? tpItemInfo->CheckURL : "https://"));

		/* 開くURL */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_VIEWURL), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->ViewURL != NULL) ? tpItemInfo->ViewURL : ""));

		/* コメント */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_COMMENT), EM_LIMITTEXT, MAXSIZE - 2, 0);
		//改行のエスケープは WWWC が戻してから渡すため、そのまま表示する
		if(tpItemInfo->Comment != NULL){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_COMMENT), WM_SETTEXT, 0, (LPARAM)tpItemInfo->Comment);
		}

		/* サイズ */
		if(tpItemInfo->Size != NULL){
			lstrcpyn(tmp, tpItemInfo->Size, BUFSIZE - 16);
			lstrcat(tmp, STR_BYTE);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_SIZE), WM_SETTEXT, 0, (LPARAM)tmp);
		}

		/* 更新日時 */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_UPDATE), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->Date != NULL) ? tpItemInfo->Date : ""));

		/* チェックした日時 */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_CHECKDATE), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->CheckDate != NULL) ? tpItemInfo->CheckDate : ""));

		/* エラー情報 */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_ERRORINFO), WM_SETTEXT, 0,
			(LPARAM)((tpItemInfo->ErrStatus != NULL) ? tpItemInfo->ErrStatus : ""));
		break;

	case WM_DRAWITEM:
		if((UINT)wParam != IDC_BUTTON_CHANGE){
			return FALSE;
		}
		//ボタンの描画
		DrawScrollControl((LPDRAWITEMSTRUCT)lParam, DFCS_SCROLLDOWN);
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDOK:
			tpItemInfo = GetItemInfo(GetParent(hDlg));
			if(tpItemInfo == NULL){
				break;
			}

			/* タイトルを設定する */
			if(tpItemInfo->Title != NULL){
				GlobalFree(tpItemInfo->Title);
			}
			len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_TITLE), WM_GETTEXTLENGTH, 0, 0) + 1;
			tpItemInfo->Title = GlobalAlloc(GPTR, len + 1);
			if(tpItemInfo->Title != NULL){
				SendMessage(GetDlgItem(hDlg, IDC_EDIT_TITLE), WM_GETTEXT, len, (LPARAM)tpItemInfo->Title);
			}

			/* URLを設定する */
			if(tpItemInfo->CheckURL != NULL){
				len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_URL), WM_GETTEXTLENGTH, 0, 0) + 1;
				buf = GlobalAlloc(GPTR, len + 1);
				if(buf != NULL){
					SendMessage(GetDlgItem(hDlg, IDC_EDIT_URL), WM_GETTEXT, len, (LPARAM)buf);
					if(lstrcmp(tpItemInfo->CheckURL, buf) != 0){
						if(tpItemInfo->Size != NULL){
							GlobalFree(tpItemInfo->Size);
							tpItemInfo->Size = NULL;
						}
						if(tpItemInfo->Date != NULL){
							GlobalFree(tpItemInfo->Date);
							tpItemInfo->Date = NULL;
						}
						if(tpItemInfo->OldDate != NULL){
							GlobalFree(tpItemInfo->OldDate);
							tpItemInfo->OldDate = NULL;
						}
						if(tpItemInfo->OldSize != NULL){
							GlobalFree(tpItemInfo->OldSize);
							tpItemInfo->OldSize = NULL;
						}
						if(tpItemInfo->DLLData1 != NULL){
							GlobalFree(tpItemInfo->DLLData1);
							tpItemInfo->DLLData1 = NULL;
						}
						if(tpItemInfo->DLLData2 != NULL){
							GlobalFree(tpItemInfo->DLLData2);
							tpItemInfo->DLLData2 = NULL;
						}
					}
					GlobalFree(buf);
				}
				GlobalFree(tpItemInfo->CheckURL);
			}
			len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_URL), WM_GETTEXTLENGTH, 0, 0) + 1;
			tpItemInfo->CheckURL = GlobalAlloc(GPTR, len + 1);
			if(tpItemInfo->CheckURL != NULL){
				SendMessage(GetDlgItem(hDlg,IDC_EDIT_URL), WM_GETTEXT, len, (LPARAM)tpItemInfo->CheckURL);
			}

			/* 開くURLを設定する */
			if(tpItemInfo->ViewURL != NULL){
				GlobalFree(tpItemInfo->ViewURL);
			}
			len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_VIEWURL), WM_GETTEXTLENGTH, 0, 0) + 1;
			tpItemInfo->ViewURL = GlobalAlloc(GPTR, len + 1);
			if(tpItemInfo->ViewURL != NULL){
				SendMessage(GetDlgItem(hDlg, IDC_EDIT_VIEWURL), WM_GETTEXT, len, (LPARAM)tpItemInfo->ViewURL);
			}

			/* コメントを設定する */
			if(tpItemInfo->Comment != NULL){
				GlobalFree(tpItemInfo->Comment);
			}
			len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_COMMENT), WM_GETTEXTLENGTH, 0, 0) + 1;
			tpItemInfo->Comment = (char *)GlobalAlloc(GPTR, len + 1);
			if(tpItemInfo->Comment != NULL){
				SendMessage(GetDlgItem(hDlg, IDC_EDIT_COMMENT), WM_GETTEXT, len, (LPARAM)tpItemInfo->Comment);
			}
			break;

		case IDC_BUTTON_GETURL:
			DialogBoxParam(ghinst, MAKEINTRESOURCE(IDD_DIALOG_URLLIST), hDlg, URLListroc, (LPARAM)hDlg);
			break;

		case IDC_BUTTON_CHANGE:		//URLの入れ替え
			/* チェックするURLの取得 */
			len = (int)SendMessage(GetDlgItem(hDlg, IDC_EDIT_URL), WM_GETTEXTLENGTH, 0, 0) + 1;
			p = GlobalAlloc(GPTR, len + 1);
			if(p != NULL){
				SendMessage(GetDlgItem(hDlg,IDC_EDIT_URL), WM_GETTEXT, len, (LPARAM)p);
				SendMessage(GetDlgItem(hDlg, IDC_EDIT_VIEWURL), WM_SETTEXT, 0, (LPARAM)p);
				GlobalFree(p);
			}
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}

static void ReqTypeEnable(HWND hDlg)
{
	if(CheckType == 1 ||
		(IsDlgButtonChecked(hDlg, IDC_CHECK_SIZE) != 0 && IsDlgButtonChecked(hDlg, IDC_CHECK_NOTAGSIZE) != 0) ||
		IsDlgButtonChecked(hDlg, IDC_CHECK_MD5) != 0 ||
		IsDlgButtonChecked(hDlg, IDC_CHECK_META) != 0){
		EnableWindow(GetDlgItem(hDlg, IDC_RADIO_REQTYPE_AUTO), FALSE);
		EnableWindow(GetDlgItem(hDlg, IDC_RADIO_REQTYPE_GET), FALSE);
	}else{
		EnableWindow(GetDlgItem(hDlg, IDC_RADIO_REQTYPE_AUTO), TRUE);
		EnableWindow(GetDlgItem(hDlg, IDC_RADIO_REQTYPE_GET), TRUE);
	}
}


/******************************************************************************

	PropertyCheckProc

	アイテムのチェック設定ダイアログ

******************************************************************************/

static INT_PTR CALLBACK PropertyCheckProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	struct TPITEM *tpItemInfo;
	char buf[BUFSIZE];
	char type[BUFSIZE];
	char name[BUFSIZE];
	char content[BUFSIZE];
	int ReqType;
	int len;
	BOOL EnableFlag;

	switch (uMsg)
	{
	case WM_INITDIALOG:
		tpItemInfo = GetItemInfo(GetParent(hDlg));
		if(tpItemInfo == NULL){
			break;
		}

		SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPE), EM_LIMITTEXT, BUFSIZE - 2, 0);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPENAME), EM_LIMITTEXT, BUFSIZE - 2, 0);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_CONTENT), EM_LIMITTEXT, BUFSIZE - 2, 0);

		switch(GetOptionInt(tpItemInfo->Option1, OP1_REQTYPE))
		{
		case 1:
			SetWindowText(GetDlgItem(hDlg, IDC_RADIO_REQTYPE_AUTO), STR_REQTYPE_AUTO_GET);
		case 0:
			CheckDlgButton(hDlg, IDC_RADIO_REQTYPE_AUTO, 1);
			break;

		case 2:
			CheckDlgButton(hDlg, IDC_RADIO_REQTYPE_GET, 1);
			break;
		}

		CheckDlgButton(hDlg, IDC_CHECK_DATE, !GetOptionInt(tpItemInfo->Option1, OP1_NODATE));
		CheckDlgButton(hDlg, IDC_CHECK_SIZE, !GetOptionInt(tpItemInfo->Option1, OP1_NOSIZE));
		CheckDlgButton(hDlg, IDC_CHECK_NOTAGSIZE, GetOptionInt(tpItemInfo->Option1, OP1_NOTAGSIZE));
		CheckDlgButton(hDlg, IDC_CHECK_MD5, GetOptionInt(tpItemInfo->Option1, OP1_MD5));

		CheckDlgButton(hDlg, IDC_CHECK_META, GetOptionInt(tpItemInfo->Option1, OP1_META));

		if(GetOptionString(tpItemInfo->Option1, buf, OP1_TYPE) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPE), WM_SETTEXT, 0, (LPARAM)buf);
		}
		if(GetOptionString(tpItemInfo->Option1, buf, OP1_NAME) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPENAME), WM_SETTEXT, 0, (LPARAM)buf);
		}
		if(GetOptionString(tpItemInfo->Option1, buf, OP1_CONTENT) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_CONTENT), WM_SETTEXT, 0, (LPARAM)buf);
		}

		if(IsDlgButtonChecked(hDlg, IDC_CHECK_SIZE) == 0){
			EnableWindow(GetDlgItem(hDlg, IDC_CHECK_NOTAGSIZE), FALSE);
		}
		if(IsDlgButtonChecked(hDlg, IDC_CHECK_META) == 0){
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_TYPE), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_TYPENAME), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_CONTENT), FALSE);
		}else{
			EnableWindow(GetDlgItem(hDlg, IDC_CHECK_DATE), FALSE);
		}
		ReqTypeEnable(hDlg);
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDC_CHECK_SIZE:
			if(IsDlgButtonChecked(hDlg, IDC_CHECK_SIZE) == 0){
				EnableWindow(GetDlgItem(hDlg, IDC_CHECK_NOTAGSIZE), FALSE);
			}else{
				EnableWindow(GetDlgItem(hDlg, IDC_CHECK_NOTAGSIZE), TRUE);
			}
			ReqTypeEnable(hDlg);
			break;

		case IDC_CHECK_META:
			EnableFlag = (IsDlgButtonChecked(hDlg, IDC_CHECK_META) == 0) ? FALSE : TRUE;

			EnableWindow(GetDlgItem(hDlg, IDC_CHECK_DATE), !EnableFlag);

			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_TYPE), EnableFlag);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_TYPENAME), EnableFlag);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_META_CONTENT), EnableFlag);

		case IDC_CHECK_NOTAGSIZE:
		case IDC_CHECK_MD5:
			ReqTypeEnable(hDlg);
			break;

		case IDOK:
			tpItemInfo = GetItemInfo(GetParent(hDlg));
			if(tpItemInfo == NULL){
				break;
			}

			if(IsDlgButtonChecked(hDlg, IDC_CHECK_DATE) == 0 &&
				IsDlgButtonChecked(hDlg, IDC_CHECK_SIZE) == 0 &&
				IsDlgButtonChecked(hDlg, IDC_CHECK_MD5) == 0 &&
				IsDlgButtonChecked(hDlg, IDC_CHECK_META) == 0){
				CheckDlgButton(hDlg, IDC_CHECK_DATE, 1);
				CheckDlgButton(hDlg, IDC_CHECK_SIZE, 1);
			}

			ReqType = GetOptionInt(tpItemInfo->Option1, OP1_REQTYPE);
			ReqType = (IsDlgButtonChecked(hDlg, IDC_RADIO_REQTYPE_GET) == 1)
				? 2 : ((ReqType == 2) ? 0 : ReqType);

			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPE), WM_GETTEXT, BUFSIZE - 1, (LPARAM)type);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_TYPENAME), WM_GETTEXT, BUFSIZE - 1, (LPARAM)name);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_META_CONTENT), WM_GETTEXT, BUFSIZE - 1, (LPARAM)content);
			//区切りになる並びを除く
			SanitizeOptionValue(type);
			SanitizeOptionValue(name);
			SanitizeOptionValue(content);

			if(tpItemInfo->Option1 != NULL){
				GlobalFree(tpItemInfo->Option1);
			}
			len = 30 + lstrlen(type) + lstrlen(name) + lstrlen(content);
			tpItemInfo->Option1 = (char *)GlobalAlloc(GPTR, len);
			if(tpItemInfo->Option1 != NULL){
				//wsprintf は 1024 文字までしか出力しないため使わない
				_snprintf_s(tpItemInfo->Option1, len, _TRUNCATE, "%d;;%d;;%d;;%d;;%d;;%s;;%s;;%s;;%d",
					ReqType,
					!IsDlgButtonChecked(hDlg, IDC_CHECK_DATE),
					!IsDlgButtonChecked(hDlg, IDC_CHECK_SIZE),
					IsDlgButtonChecked(hDlg, IDC_CHECK_NOTAGSIZE),
					IsDlgButtonChecked(hDlg, IDC_CHECK_META),
					type, name, content,
					IsDlgButtonChecked(hDlg, IDC_CHECK_MD5));
			}
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}


/******************************************************************************

	PropertyOptionProc

	アイテムのオプション設定ダイアログ

******************************************************************************/

static INT_PTR CALLBACK PropertyOptionProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	struct TPITEM *tpItemInfo;
	char buf[BUFSIZE];
	char proxy[BUFSIZE];
	char port[BUFSIZE];
	char user[BUFSIZE];
	char pass[BUFSIZE];
	char epass[PASS_BUFSIZE];
	char referer[BUFSIZE];
	char ua[BUFSIZE];
	char nb[16], sb[16], ub[16];
	char *vals[9];
	char ignorecert[2];
	char *opt, *opt2;
	BOOL EnableFlag;

	switch (uMsg)
	{
	case WM_INITDIALOG:
		tpItemInfo = GetItemInfo(GetParent(hDlg));
		if(tpItemInfo == NULL){
			break;
		}

		/* アイテムの情報が空でない場合はアイテムの内容を表示する */
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY), EM_LIMITTEXT, BUFSIZE - 2, 0);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), EM_LIMITTEXT, BUFSIZE - 2, 0);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_REFERER), EM_LIMITTEXT, BUFSIZE - 2, 0);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_USERAGENT), EM_LIMITTEXT, BUFSIZE - 2, 0);

		CheckDlgButton(hDlg, IDC_CHECK_NOPROXY, GetOptionInt(tpItemInfo->Option2, OP2_NOPROXY));
		CheckDlgButton(hDlg, IDC_CHECK_SETPROXY, GetOptionInt(tpItemInfo->Option2, OP2_SETPROXY));

		if(GetOptionString(tpItemInfo->Option2, buf, OP2_PROXY) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY), WM_SETTEXT, 0, (LPARAM)buf);
		}

		if(GetOptionString(tpItemInfo->Option2, buf, OP2_PORT) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), WM_SETTEXT, 0, (LPARAM)buf);
		}

		CheckDlgButton(hDlg, IDC_CHECK_USEPASS, GetOptionInt(tpItemInfo->Option2, OP2_USEPASS));

		if(GetOptionString(tpItemInfo->Option2, buf, OP2_USER) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_USER), WM_SETTEXT, 0, (LPARAM)buf);
		}

		if(GetOptionStringEx(tpItemInfo->Option2, epass, PASS_BUFSIZE, OP2_PASS) == TRUE){
			DecodePassword(epass, pass, BUFSIZE);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PASS), WM_SETTEXT, 0, (LPARAM)pass);
			SecureZeroMemory(pass, sizeof(pass));
		}

		if(GetOptionString(tpItemInfo->Option2, buf, OP2_REFERER) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_REFERER), WM_SETTEXT, 0, (LPARAM)buf);
		}

		CheckDlgButton(hDlg, IDC_CHECK_IGNORECERT, GetOptionInt(tpItemInfo->Option2, OP2_IGNORECERT));
		if(GetOptionString(tpItemInfo->Option2, buf, OP2_USERAGENT) == TRUE){
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_USERAGENT), WM_SETTEXT, 0, (LPARAM)buf);
		}

		if(IsDlgButtonChecked(hDlg, IDC_CHECK_NOPROXY) != 0){
			EnableWindow(GetDlgItem(hDlg, IDC_CHECK_SETPROXY), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), FALSE);
		}
		if(IsDlgButtonChecked(hDlg, IDC_CHECK_SETPROXY) == 0){
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), FALSE);
		}
		if(IsDlgButtonChecked(hDlg, IDC_CHECK_USEPASS) == 0){
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_USER), FALSE);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PASS), FALSE);
		}
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDC_CHECK_NOPROXY:
			if(IsDlgButtonChecked(hDlg, IDC_CHECK_NOPROXY) != 0){
				EnableWindow(GetDlgItem(hDlg, IDC_CHECK_SETPROXY), FALSE);
				EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY), FALSE);
				EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), FALSE);
			}else{
				EnableWindow(GetDlgItem(hDlg, IDC_CHECK_SETPROXY), TRUE);
				if(IsDlgButtonChecked(hDlg, IDC_CHECK_SETPROXY) != 0){
					EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY), TRUE);
					EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), TRUE);
				}
			}
			break;

		case IDC_CHECK_SETPROXY:
			EnableFlag = (IsDlgButtonChecked(hDlg, IDC_CHECK_SETPROXY) == 0) ? FALSE : TRUE;

			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY), EnableFlag);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), EnableFlag);
			break;

		case IDC_CHECK_USEPASS:
			EnableFlag = (IsDlgButtonChecked(hDlg, IDC_CHECK_USEPASS) == 0) ? FALSE : TRUE;

			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_USER), EnableFlag);
			EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PASS), EnableFlag);
			break;

		case IDOK:
			tpItemInfo = GetItemInfo(GetParent(hDlg));
			if(tpItemInfo == NULL){
				break;
			}

			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY), WM_GETTEXT, BUFSIZE - 1, (LPARAM)proxy);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PROXY_PORT), WM_GETTEXT, BUFSIZE - 1, (LPARAM)port);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_USER), WM_GETTEXT, BUFSIZE - 1, (LPARAM)user);
			//従来の形式では2倍の長さになるため半分までとする
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PASS), WM_GETTEXT, BUFSIZE / 2, (LPARAM)pass);
			if(EncodePassword(pass, epass, PASS_BUFSIZE) == FALSE){
				//暗号化失敗時は既存の保存パスワードを維持する
				if(GetOptionStringEx(tpItemInfo->Option2, epass, PASS_BUFSIZE, OP2_PASS) == FALSE){
					*epass = '\0';
				}
			}
			SecureZeroMemory(pass, sizeof(pass));
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_REFERER), WM_GETTEXT, BUFSIZE - 1, (LPARAM)referer);
			*ua = '\0';
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_USERAGENT), WM_GETTEXT, BUFSIZE - 1, (LPARAM)ua);
			NormalizeUserAgent(ua);
			//区切りになる並びを除く (後ろの項目がずれないようにする)
			SanitizeOptionValue(proxy);
			SanitizeOptionValue(port);
			SanitizeOptionValue(user);
			SanitizeOptionValue(referer);
			SanitizeOptionValue(ua);

			//アーカイブの設定など、以降の項目はそのまま残す
			wsprintf(nb, "%d", IsDlgButtonChecked(hDlg, IDC_CHECK_NOPROXY));
			wsprintf(sb, "%d", IsDlgButtonChecked(hDlg, IDC_CHECK_SETPROXY));
			wsprintf(ub, "%d", IsDlgButtonChecked(hDlg, IDC_CHECK_USEPASS));
			vals[OP2_NOPROXY] = nb;
			vals[OP2_SETPROXY] = sb;
			vals[OP2_PROXY] = proxy;
			vals[OP2_PORT] = port;
			vals[OP2_USEPASS] = ub;
			vals[OP2_USER] = user;
			vals[OP2_PASS] = epass;
			vals[OP2_REFERER] = referer;
						ignorecert[0] = IsDlgButtonChecked(hDlg, IDC_CHECK_IGNORECERT) ? '1' : '0';
			ignorecert[1] = '\0';
			vals[OP2_IGNORECERT] = ignorecert;
			opt = ReplaceOptionFields(tpItemInfo->Option2, 0, 9, vals);
			SecureZeroMemory(epass, sizeof(epass));
			if(opt != NULL){
				//User-Agent (アーカイブの設定の後の項目)
				vals[0] = ua;
				opt2 = ReplaceOptionFields(opt, OP2_USERAGENT, 1, vals);
				if(opt2 != NULL){
					SecureZeroMemory(opt, lstrlen(opt));
					GlobalFree(opt);
					opt = opt2;
				}
				if(tpItemInfo->Option2 != NULL){
					GlobalFree(tpItemInfo->Option2);
				}
				tpItemInfo->Option2 = opt;
			}
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}


/******************************************************************************

	ArchiveEnable

	アーカイブの設定の有効、無効を切り替える

******************************************************************************/

static void ArchiveEnable(HWND hDlg)
{
	BOOL flag = (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE) == 1) ? TRUE : FALSE;

	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_ARCHIVE_IMAGE), flag);
	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_ARCHIVE_CSS), flag);
	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_ARCHIVE_JS), flag);
	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_ARCHIVE_BROWSER), flag);
	EnableWindow(GetDlgItem(hDlg, IDC_EDIT_ARCHIVE_GEN), flag);
}


/******************************************************************************

	PropertyArchiveProc

	アイテムのアーカイブ設定ダイアログ (Option2 の OP2_NOARCHIVE 以降に保存)

******************************************************************************/

static INT_PTR CALLBACK PropertyArchiveProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	struct TPITEM *tpItemInfo;
	char val[6][16];
	char *vals[6];
	char *opt, *opt2;
	char path[MAX_PATH];
	int i, gen;
	BOOL changed, translated;

	switch (uMsg)
	{
	case WM_INITDIALOG:
		tpItemInfo = GetItemInfo(GetParent(hDlg));
		if(tpItemInfo == NULL){
			break;
		}
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE, (GetOptionInt(tpItemInfo->Option2, OP2_NOARCHIVE) == 1) ? 0 : 1);
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE_IMAGE, (GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_NOIMAGE) == 1) ? 0 : 1);
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE_CSS, (GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_NOCSS) == 1) ? 0 : 1);
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE_JS, (GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_JS) == 1) ? 1 : 0);
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE_BROWSER, (GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_BROWSER) == 1) ? 1 : 0);
		gen = Archive_GetGeneration(tpItemInfo->Option2);
		SendDlgItemMessage(hDlg, IDC_EDIT_ARCHIVE_GEN, EM_LIMITTEXT, 3, 0);
		SetDlgItemInt(hDlg, IDC_EDIT_ARCHIVE_GEN, gen, FALSE);
		ShowWindow(GetDlgItem(hDlg, IDC_STATIC_ARCHIVE_GLOBAL), (ArchiveGlobal == 0) ? SW_SHOW : SW_HIDE);
		ShowWindow(GetDlgItem(hDlg, IDC_STATIC_ARCHIVE_AUTH), (Archive_IsAuthItem(tpItemInfo) == TRUE) ? SW_SHOW : SW_HIDE);
		ShowWindow(GetDlgItem(hDlg, IDC_STATIC_ARCHIVE_NOBROWSER), (Archive_FindBrowser(path) == FALSE) ? SW_SHOW : SW_HIDE);
		//アーカイブが無い場合は削除できない
		EnableWindow(GetDlgItem(hDlg, IDC_BUTTON_ARCHIVE_DELETE), Archive_Exists(hDlg, tpItemInfo));
		ArchiveEnable(hDlg);
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDC_CHECK_ARCHIVE:
			ArchiveEnable(hDlg);
			break;

		case IDC_BUTTON_ARCHIVE_DELETE:
			//アーカイブの削除 (確認後すぐに削除する)
			tpItemInfo = GetItemInfo(GetParent(hDlg));
			if(tpItemInfo == NULL ||
				MessageBox(hDlg, STR_Q_MSG_ARCHIVE_DELETE, STR_ERR_TITLE_ARCHIVE, MB_ICONQUESTION | MB_YESNO | MB_DEFBUTTON2) != IDYES){
				break;
			}
			switch(Archive_Delete(hDlg, tpItemInfo))
			{
			case 1:
			case 0:
				MessageBox(hDlg, STR_MSG_ARCHIVE_DELETED, STR_ERR_TITLE_ARCHIVE, MB_ICONINFORMATION);
				break;
			case -1:
				MessageBox(hDlg, STR_ERR_MSG_ARCHIVE_BUSY, STR_ERR_TITLE_ARCHIVE, MB_ICONEXCLAMATION);
				break;
			default:
				MessageBox(hDlg, STR_ERR_MSG_ARCHIVE_DELETE, STR_ERR_TITLE_ARCHIVE, MB_ICONEXCLAMATION);
				break;
			}
			EnableWindow(GetDlgItem(hDlg, IDC_BUTTON_ARCHIVE_DELETE), Archive_Exists(hDlg, tpItemInfo));
			break;

		case IDOK:
			tpItemInfo = GetItemInfo(GetParent(hDlg));
			if(tpItemInfo == NULL){
				break;
			}
			//空の場合は 1、0 は上限なし
			gen = GetDlgItemInt(hDlg, IDC_EDIT_ARCHIVE_GEN, &translated, FALSE);
			gen = (translated == FALSE) ? 1 : ((gen > ARCHIVE_GEN_MAX) ? ARCHIVE_GEN_MAX : gen);
			wsprintf(val[0], "%d", (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE) == 1) ? 0 : 1);
			wsprintf(val[1], "%d", (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE_IMAGE) == 1) ? 0 : 1);
			wsprintf(val[2], "%d", (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE_CSS) == 1) ? 0 : 1);
			wsprintf(val[3], "%d", (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE_JS) == 1) ? 1 : 0);
			wsprintf(val[4], "%d", gen);
			wsprintf(val[5], "%d", (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE_BROWSER) == 1) ? 1 : 0);
			for(i = 0; i < 6; i++){
				vals[i] = val[i];
			}
			//アーカイブするデータの設定が変わったか
			changed = (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE) == 1 && (
				GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_NOIMAGE) != ((val[1][0] == '1') ? 1 : 0) ||
				GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_NOCSS) != ((val[2][0] == '1') ? 1 : 0) ||
				GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_JS) != ((val[3][0] == '1') ? 1 : 0) ||
				GetOptionInt(tpItemInfo->Option2, OP2_ARCHIVE_BROWSER) != ((val[5][0] == '1') ? 1 : 0))) ? TRUE : FALSE;
			//OP2_NOARCHIVE からの 5 項目と、離れた位置にある OP2_ARCHIVE_BROWSER を置き換える
			opt = ReplaceOptionFields(tpItemInfo->Option2, OP2_NOARCHIVE, 5, vals);
			if(opt != NULL){
				opt2 = ReplaceOptionFields(opt, OP2_ARCHIVE_BROWSER, 1, &vals[5]);
				if(opt2 != NULL){
					GlobalFree(opt);
					opt = opt2;
				}
				if(tpItemInfo->Option2 != NULL){
					GlobalFree(tpItemInfo->Option2);
				}
				tpItemInfo->Option2 = opt;
			}
			//変更前の設定のアーカイブを削除する (次のチェックで作成される)
			if(changed == TRUE && Archive_Exists(hDlg, tpItemInfo) == TRUE &&
				MessageBox(hDlg, STR_Q_MSG_ARCHIVE_CHANGED, STR_ERR_TITLE_ARCHIVE, MB_ICONQUESTION | MB_YESNO) == IDYES){
				switch(Archive_Delete(hDlg, tpItemInfo))
				{
				case 1:
				case 0:
					break;
				case -1:
					MessageBox(hDlg, STR_ERR_MSG_ARCHIVE_BUSY, STR_ERR_TITLE_ARCHIVE, MB_ICONEXCLAMATION);
					break;
				default:
					MessageBox(hDlg, STR_ERR_MSG_ARCHIVE_DELETE, STR_ERR_TITLE_ARCHIVE, MB_ICONEXCLAMATION);
					break;
				}
			}
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}


/******************************************************************************

	ProtocolPropertyArchiveProc

	プロトコルのアーカイブ設定ダイアログ

******************************************************************************/

static INT_PTR CALLBACK ProtocolPropertyArchiveProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	char buf[BUFSIZE];
	char path[MAX_PATH];
	DWORD attr;

	switch (uMsg)
	{
	case WM_INITDIALOG:
		CheckDlgButton(hDlg, IDC_CHECK_ARCHIVE_GLOBAL, (ArchiveGlobal != 0) ? 1 : 0);
		SendDlgItemMessage(hDlg, IDC_EDIT_ARCHIVE_BROWSER, EM_LIMITTEXT, BUFSIZE - 1, 0);
		SetDlgItemText(hDlg, IDC_EDIT_ARCHIVE_BROWSER, ArchiveBrowser);
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDC_BUTTON_ARCHIVE_BROWSER:
			if(FileSelect(hDlg, "*.exe", STR_FILTER_EXESELECT, STR_TITLE_FILESELECT, buf, NULL, 1) == -1){
				break;
			}
			SetDlgItemText(hDlg, IDC_EDIT_ARCHIVE_BROWSER, buf);
			break;

		case IDC_BUTTON_ARCHIVE_FOLDER:
			if(Archive_GetRoot(GetParent(hDlg), path) == FALSE ||
				(attr = GetFileAttributes(path)) == INVALID_FILE_ATTRIBUTES || (attr & FILE_ATTRIBUTE_DIRECTORY) == 0){
				MessageBox(hDlg, STR_MSG_ARCHIVE_NOFOLDER, STR_ERR_TITLE_ARCHIVE, MB_ICONINFORMATION);
				break;
			}
			ExecItem(hDlg, path, NULL);
			break;

		case IDOK:
			ArchiveGlobal = (IsDlgButtonChecked(hDlg, IDC_CHECK_ARCHIVE_GLOBAL) == 1) ? 1 : 0;
			wsprintf(buf, "%d", ArchiveGlobal);
			WritePrivateProfileString("ARCHIVE", "Enable", buf, app_path);
			GetDlgItemText(hDlg, IDC_EDIT_ARCHIVE_BROWSER, ArchiveBrowser, BUFSIZE - 1);
			WritePrivateProfileString("ARCHIVE", "Browser", ArchiveBrowser, app_path);
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}


/******************************************************************************

	HTTP_Property

	アイテムのプロパティ表示

******************************************************************************/

__declspec(dllexport) int CALLBACK HTTP_Property(HWND hWnd, struct TPITEM *tpItemInfo)
{
#define sizeof_PROPSHEETHEADER		40	//古いコモンコントロール対策
	PROPSHEETPAGE psp;
	PROPSHEETHEADER psh;
	HPROPSHEETPAGE hpsp[4];
	char *title;
	int i;

	for(i = 0; i < MAXPROPITEM; i++){
		if(ItemProp[i].hWnd == NULL){
			break;
		}
	}
	if(i >= MAXPROPITEM){
		return -1;
	}

	if(tpItemInfo->Title != NULL){
		title = (char *)GlobalAlloc(GPTR, lstrlen(tpItemInfo->Title) + lstrlen(STR_TITLE_PROP) + 1);
		if(title != NULL){
			wsprintf(title, STR_TITLE_PROP, tpItemInfo->Title);
		}
	}else{
		title = (char *)GlobalAlloc(GPTR, lstrlen(STR_TITLE_ADDITEM) + 1);
		if(title != NULL){
			lstrcpy(title, STR_TITLE_ADDITEM);
		}
	}

	ZeroMemory(&psp, sizeof(PROPSHEETPAGE));
	psp.dwSize = sizeof(PROPSHEETPAGE);
	psp.dwFlags = PSP_DEFAULT;
	psp.hInstance = ghinst;

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_HTTPPROP);
	psp.pfnDlgProc = PropertyProc;
	hpsp[0] = CreatePropertySheetPage(&psp);

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_HTTPPROP_CHECK);
	psp.pfnDlgProc = PropertyCheckProc;
	hpsp[1] = CreatePropertySheetPage(&psp);

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_HTTPPROP_OPTION);
	psp.pfnDlgProc = PropertyOptionProc;
	hpsp[2] = CreatePropertySheetPage(&psp);

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_HTTPPROP_ARCHIVE);
	psp.pfnDlgProc = PropertyArchiveProc;
	hpsp[3] = CreatePropertySheetPage(&psp);

	ZeroMemory(&psh, sizeof(PROPSHEETHEADER));
	psh.dwSize = sizeof(PROPSHEETHEADER);
	psh.dwFlags = PSH_NOAPPLYNOW;
	psh.hInstance = ghinst;
	psh.hwndParent = hWnd;
	psh.pszCaption = title;
	psh.nPages = sizeof(hpsp) / sizeof(HPROPSHEETPAGE);
	psh.phpage = hpsp;
	psh.nStartPage = 0;

	gItemInfo = tpItemInfo;
	PropRet = -1;

	PropertySheet(&psh);

	DeleteItemInfo(tpItemInfo);
	if(title != NULL){
		GlobalFree(title);
	}
	return PropRet;
}


/******************************************************************************

	ProtocolPropertyCheckProc

	プロトコルのプロパティ設定ダイアログ

******************************************************************************/

static void EnableProxyControls(HWND hDlg)
{
	BOOL named = (IsDlgButtonChecked(hDlg, IDC_RADIO_USEPROXY) == BST_CHECKED) ? TRUE : FALSE;
	BOOL any = (named == TRUE || IsDlgButtonChecked(hDlg, IDC_RADIO_SYSPROXY) == BST_CHECKED) ? TRUE : FALSE;
	BOOL pass = (any == TRUE && IsDlgButtonChecked(hDlg, IDC_CHECK_USEPASS) == BST_CHECKED) ? TRUE : FALSE;

	EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PSERVER), named);
	EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PPORT), named);
	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_NOCACHE), any);
	EnableWindow(GetDlgItem(hDlg, IDC_CHECK_USEPASS), any);
	EnableWindow(GetDlgItem(hDlg, IDC_EDIT_USER), pass);
	EnableWindow(GetDlgItem(hDlg, IDC_EDIT_PASS), pass);
}

static INT_PTR CALLBACK ProtocolPropertyCheckProc(HWND hDlg, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	char encpass[PASS_ENC_SIZE];
	char buf[BUFSIZE];

	switch (uMsg)
	{
	case WM_INITDIALOG:
		wsprintf(buf, "%ld", TimeOut);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_TIMEOUIT), WM_SETTEXT, 0, (LPARAM)buf);

		CheckDlgButton(hDlg, IDC_CHECK_REQGET, CheckType);

		CheckDlgButton(hDlg, (Proxy == PROXY_NAMED) ? IDC_RADIO_USEPROXY :
			((Proxy == PROXY_SYSTEM) ? IDC_RADIO_SYSPROXY : IDC_RADIO_NOPROXY), BST_CHECKED);

		SendMessage(GetDlgItem(hDlg, IDC_EDIT_PSERVER), WM_SETTEXT, 0, (LPARAM)pServer);
		wsprintf(buf,"%ld", pPort);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_PPORT), WM_SETTEXT, 0, (LPARAM)buf);

		CheckDlgButton(hDlg, IDC_CHECK_NOCACHE, pNoCache);

		CheckDlgButton(hDlg, IDC_CHECK_USEPASS, pUsePass);
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_USER), WM_SETTEXT, 0, (LPARAM)pUser);
		EnsureProxyPassword();
		SendMessage(GetDlgItem(hDlg, IDC_EDIT_PASS), WM_SETTEXT, 0, (LPARAM)pPass);

		EnableProxyControls(hDlg);
		break;

	case WM_NOTIFY:
		return OptionNotifyProc(hDlg, uMsg, wParam, lParam);

	case WM_COMMAND:
		switch(wParam)
		{
		case IDC_RADIO_NOPROXY:
		case IDC_RADIO_SYSPROXY:
		case IDC_RADIO_USEPROXY:
		case IDC_CHECK_USEPASS:
			EnableProxyControls(hDlg);
			break;

		case IDOK:
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_TIMEOUIT), WM_GETTEXT, BUFSIZE - 1, (LPARAM)buf);
			TimeOut = atoi(buf);
			CheckType = IsDlgButtonChecked(hDlg, IDC_CHECK_REQGET);

			Proxy = (IsDlgButtonChecked(hDlg, IDC_RADIO_USEPROXY) == BST_CHECKED) ? PROXY_NAMED :
				((IsDlgButtonChecked(hDlg, IDC_RADIO_SYSPROXY) == BST_CHECKED) ? PROXY_SYSTEM : PROXY_NONE);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PSERVER), WM_GETTEXT, BUFSIZE - 1, (LPARAM)pServer);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PPORT), WM_GETTEXT, BUFSIZE - 1, (LPARAM)buf);
			pPort = atoi(buf);

			pNoCache = IsDlgButtonChecked(hDlg, IDC_CHECK_NOCACHE);

			pUsePass = IsDlgButtonChecked(hDlg, IDC_CHECK_USEPASS);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_USER), WM_GETTEXT, BUFSIZE - 1, (LPARAM)pUser);
			SendMessage(GetDlgItem(hDlg, IDC_EDIT_PASS), WM_GETTEXT, BUFSIZE - 1, (LPARAM)pPass);

			wsprintf(buf, "%ld", TimeOut);
			WritePrivateProfileString("CHECK", "TimeOut", buf, app_path);
			wsprintf(buf, "%ld", CheckType);
			WritePrivateProfileString("CHECK", "CheckType", buf, app_path);

			wsprintf(buf, "%ld", Proxy);
			WritePrivateProfileString("PROXY", "Proxy", buf, app_path);
			WritePrivateProfileString("PROXY", "pServer", pServer, app_path);
			wsprintf(buf, "%ld",pPort);
			WritePrivateProfileString("PROXY", "pPort", buf, app_path);

			wsprintf(buf, "%ld", pNoCache);
			WritePrivateProfileString("PROXY", "pNoCache", buf, app_path);

			wsprintf(buf, "%ld", pUsePass);
			WritePrivateProfileString("PROXY", "pUsePass", buf, app_path);
			WritePrivateProfileString("PROXY", "pUser", pUser, app_path);
			if(EncodePassword(pPass, encpass, PASS_ENC_SIZE) == FALSE){
				*encpass = '\0';
			}
			WritePrivateProfileString("PROXY", "pPass", encpass, app_path);
			break;
		}
		break;

	default:
		return FALSE;
	}
	return TRUE;
}


/******************************************************************************

	ViewProtocolProperties

	プロトコルのプロパティ表示

******************************************************************************/

__declspec(dllexport) int CALLBACK HTTP_ProtocolProperty(HWND hWnd)
{
#define sizeof_PROPSHEETHEADER		40	//古いコモンコントロール対策
	PROPSHEETPAGE psp;
	PROPSHEETHEADER psh;
	HPROPSHEETPAGE hpsp[2];

	ZeroMemory(&psp, sizeof(PROPSHEETPAGE));
	psp.dwSize = sizeof(PROPSHEETPAGE);
	psp.dwFlags = PSP_DEFAULT;
	psp.hInstance = ghinst;

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_PROTOCOLPROP_CHECK);
	psp.pfnDlgProc = ProtocolPropertyCheckProc;
	hpsp[0] = CreatePropertySheetPage(&psp);

	psp.pszTemplate = MAKEINTRESOURCE(IDD_DIALOG_PROTOCOLPROP_ARCHIVE);
	psp.pfnDlgProc = ProtocolPropertyArchiveProc;
	hpsp[1] = CreatePropertySheetPage(&psp);

	ZeroMemory(&psh, sizeof(PROPSHEETHEADER));
	psh.dwSize = sizeof(PROPSHEETHEADER);
	psh.dwFlags = PSH_NOAPPLYNOW;
	psh.hInstance = ghinst;
	psh.hwndParent = hWnd;
	psh.pszCaption = STR_TITLE_SETHTTP;
	psh.nPages = sizeof(hpsp) / sizeof(HPROPSHEETPAGE);
	psh.phpage = hpsp;
	psh.nStartPage = 0;

	PropRet = -1;
	PropertySheet(&psh);
	return 1;
}
/* End of source */
