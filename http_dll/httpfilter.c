/**************************************************************************

	WWWC (wwwc.dll)

	httpfilter.c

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

#include "String.h"
#include "httpfilter.h"
#include "http.h"
#include "wwwcdll.h"
#include "resource.h"


/**************************************************************************
	Define
**************************************************************************/

#define FILE_FILTER					"filter.txt"


/**************************************************************************
	Global Variables
**************************************************************************/

char fpath[PATH_BUFSIZE];

FILTER *FilterInfo;
int FilterCount;

//外部参照
extern HINSTANCE ghinst;


/**************************************************************************
	Local Function Prototypes
**************************************************************************/

static char *FindStr(char *buf, char *Str, int len, BOOL first, BOOL icase, char **lag);
static char *ConvStr(char *buf);
static BOOL FindFIlterString(char *buf, char *sStr, char **ts, char **te, BOOL icase, char **lag);
static BOOL StrFilter(char *buf, char *sStr, char *eStr, int f, BOOL icase);
static BOOL RepeatFilter(char *buf, char *sStr, char *eStr, BOOL icase);
static char *AllocItemStr(char *buf, char **ret);


/* フィルタの検索の処理量 (繰り返しのフィルタで処理が終わらなくなるのを防ぐ) */
#define FILTER_WORK_MAX				0x200000000ui64
#define FILTER_WORK_COMPARE			32
static unsigned __int64 FilterWork;

/* 並べ替えの規則で無視されたり他の文字と同じ扱いになったりしない ASCII の文字か */
#define IS_PLAIN_CHAR(c)			((c) > 0x20 && (c) < 0x7F && (c) != '-' && (c) != '\'')
#define TO_LOWER_CHAR(c)			(((c) >= 'A' && (c) <= 'Z') ? ((c) - 'A' + 'a') : (c))


/******************************************************************************

	FindStr

	タグ単位で文字列の検索
	lag が NULL 以外の場合は、検索を終えた位置から検索する文字列の長さ以上手前の
	文字の境界を返す (その位置より前には一致する文字列が無い)

******************************************************************************/

static char *FindStr(char *buf, char *Str, int len, BOOL first, BOOL icase, char **lag)
{
	char *p, *q, *n;
	BOOL TagFlag = FALSE;
	BOOL plain = (len > 0 && IS_PLAIN_CHAR(*Str)) ? TRUE : FALSE;
	char c = (icase == FALSE) ? *Str : TO_LOWER_CHAR(*Str);

	if(lag != NULL){
		*lag = buf;
	}
	for(p = q = buf; *p != '\0'; p++){
		FilterWork++;
		if(lag != NULL){
			//p と同じ進み方で、len + 2 バイト以上手前の位置まで進める (UTF-8 文字境界を維持)
			for(;;){
				unsigned char uc = (unsigned char)*q;
				int step = ((uc & 0x80) == 0) ? 1 : ((uc & 0xE0) == 0xC0) ? 2 : ((uc & 0xF0) == 0xE0) ? 3 : ((uc & 0xF8) == 0xF0) ? 4 : 1;
				n = q + step;
				if(n + len + 2 > p) break;
				q = n;
			}
			*lag = q;
		}
		//先頭の文字が明らかに違う場合は比較を省く
		if(!(plain == TRUE && IS_PLAIN_CHAR(*p) && ((icase == FALSE) ? *p : TO_LOWER_CHAR(*p)) != c)){
			FilterWork += FILTER_WORK_COMPARE;
			if(((icase == FALSE) ? lstrcmpn : lstrcmpni)(Str, p, len) == 0){
				return p;
			}
		}
		if(IsDBCSLeadByte((BYTE)*p) == TRUE && *(p + 1) != '\0'){
			p++;
			continue;
		}
		if(first == TRUE){
			continue;
		}
		switch(*p)
		{
		case '<':
			TagFlag = TRUE;
			break;
		case '>':
			if(TagFlag != TRUE) return NULL;
			TagFlag = FALSE;
			break;
		}
	}
	return NULL;
}


/******************************************************************************

	ConvStr

	制御文字列の変換

******************************************************************************/

static char *ConvStr(char *buf)
{
	char *ret;
	char *p, *r;

	ret = (char *)LocalAlloc(LMEM_FIXED, lstrlen(buf) + 1);
	if(ret == NULL) return ret;

	for(p = buf, r = ret; *p != '\0'; p++){
		if(IsDBCSLeadByte((BYTE)*p) == TRUE && *(p + 1) != '\0'){
			*(r++) = *(p++);
			*(r++) = *p;
		}else if(*p == '\\' && *(p + 1) != '\0'){
			p++;
			switch(*p){
			case '\\':
				*(r++) = '\\';
				break;
			case 'n':
				*(r++) = '\n';
				break;
			case 't':
				*(r++) = '\t';
				break;
			default:
				//\\、\n、\t 以外はそのまま (C:\data などのパス)
				*(r++) = '\\';
				*(r++) = *p;
				break;
			}
		}else{
			*(r++) = *p;
		}
	}
	*r = '\0';
	return ret;
}


/******************************************************************************

	CRLFConv

	改行文字の変換

******************************************************************************/

static void CRLFConv(char *buf)
{
	char *p, *r;

	for(p = r = buf; *p != '\0'; p++){
		if(IsDBCSLeadByte((BYTE)*p) == TRUE && *(p + 1) != '\0'){
			*(r++) = *(p++);
			*(r++) = *p;
			continue;
		}
		if(*p == '\r'){
			*(r++) = '\n';
			if(*(p + 1) == '\n'){
				p++;
			}
			continue;
		}
		*(r++) = *p;
	}
	*r = '\0';
}


/******************************************************************************

	FindFIlterString

	文字列を検索して開始と終了位置を取得

******************************************************************************/

static BOOL FindFIlterString(char *buf, char *sStr, char **ts, char **te, BOOL icase, char **lag)
{
	char *p, *r, *t;
	char *cStr;
	int len;

	if(lag != NULL){
		*lag = NULL;
	}
	if(sStr == NULL || *sStr == '\0'){
		return FALSE;
	}

	t = buf;

	cStr = ConvStr(sStr);
	if(cStr == NULL) return FALSE;
	for(p = cStr; *p == '*'; p++);

	//途中に * を含む場合は、手前の位置から一致することがあるため lag を使用しない
	if(lag != NULL){
		for(r = p; *r != '\0' && *r != '*'; r++);
		for(; *r == '*'; r++);
		if(*r != '\0'){
			lag = NULL;
		}
	}

	while(*p != '\0'){
		for(r = p; *r != '\0' && *r != '*'; r++);
		len = (int)(r - p);

		t = FindStr(t, p, len, ((*ts == NULL) ? TRUE : FALSE), icase, lag);
		if(t == NULL){
			if(*ts == NULL){
				LocalFree(cStr);
				return FALSE;
			}
			r = cStr;
			t = *ts + 1;
			*ts = NULL;
		}else{
			if(*ts == NULL) *ts = t;
			t += len;
		}
		for(p = r; *p == '*'; p++);
	}
	if(p == cStr || *ts == NULL){
		LocalFree(cStr);
		return FALSE;
	}
	LocalFree(cStr);
	*te = t;
	return TRUE;
}


/******************************************************************************

	StrFilter

	文字列にフィルタをかける

******************************************************************************/

static BOOL StrFilter(char *buf, char *sStr, char *eStr, int f, BOOL icase)
{
	char *s1 = NULL, *e1 = NULL;
	char *s2 = NULL, *e2 = NULL;

	//開始位置の検索
	if(FindFIlterString(buf, sStr, &s1, &e1, icase, NULL) == FALSE){
		return FALSE;
	}

	//終了位置の検索
	if(eStr != NULL && *eStr != '\0'){
		if(FindFIlterString(e1, eStr, &s2, &e2, icase, NULL) == FALSE){
			return FALSE;
		}
		e1 = e2;
	}

	if(f == 0){
		//文字列の削除
		MoveMemory(s1, e1, lstrlen(e1) + 1);
	}else{
		//文字列の抽出
		lstrcpyn(buf, s1, (int)(e1 - s1 + 1));
	}
	return TRUE;
}


/******************************************************************************

	RepeatFilter

	一致しなくなるまで繰り返して文字列を削除する (一度も削除しなかった場合は FALSE)

	削除のたびに先頭から検索し直して後ろを詰めると、一致が多いページで処理が
	終わらなくなる。開始文字列の途中に * が無い場合は、削除した位置より手前に
	一致する文字列が無いため、確定した部分 (buf から w) と検索する部分 (a 以降) に
	分け、削除した位置の少し手前 (lag) から検索を続ける。結果は先頭から検索し直す
	場合と同じになる。

******************************************************************************/

static BOOL RepeatFilter(char *buf, char *sStr, char *eStr, BOOL icase)
{
	char *w = buf, *a = buf;
	char *s1, *e1, *s2, *e2, *lag;
	BOOL ret = FALSE;
	size_t n;

	FilterWork = 0;
	while(FilterWork < FILTER_WORK_MAX){
		//開始位置の検索
		s1 = e1 = lag = NULL;
		if(FindFIlterString(a, sStr, &s1, &e1, icase, &lag) == FALSE){
			break;
		}
		//終了位置の検索
		if(eStr != NULL && *eStr != '\0'){
			s2 = e2 = NULL;
			if(FindFIlterString(e1, eStr, &s2, &e2, icase, NULL) == FALSE){
				break;
			}
			e1 = e2;
		}
		ret = TRUE;
		if(lag == NULL){
			//手前から一致することがある場合は先頭から検索し直す
			MoveMemory(s1, e1, lstrlen(e1) + 1);
			continue;
		}
		//lag より前は確定し、lag から削除した位置までを残りの直前に移して検索を続ける
		n = lag - a;
		MoveMemory(w, a, n);
		w += n;
		n = s1 - lag;
		MoveMemory(e1 - n, lag, n);
		a = e1 - n;
	}
	if(a != w){
		MoveMemory(w, a, lstrlen(a) + 1);
	}
	return ret;
}


/******************************************************************************

	FilterMatch

	フィルタ対象文字列のチェック

******************************************************************************/

BOOL FilterMatch(char *url)
{
	int i;

	if(FilterInfo == NULL) return FALSE;

	for(i = 0; i < FilterCount; i++){
		if((FilterInfo + i)->url == NULL){
			continue;
		}
		if(str_match((FilterInfo + i)->url, url) == TRUE){
			return TRUE;
		}
	}
	return FALSE;
}


/******************************************************************************

	FilterCheck

	フィルタをかける
	*pbuf (GlobalAlloc) の HeadSize 以降を、変換してフィルタをかけた文字列に置き換える

******************************************************************************/

BOOL FilterCheck(char *url, char **pbuf, int HeadSize)
{
	char *buf = *pbuf + HeadSize;
	char *tmp = NULL;
	char *newbuf;
	BOOL rc = TRUE;
	int i;

	if(FilterInfo == NULL) return FALSE;

	for(i = 0; i < FilterCount; i++){
		if((FilterInfo + i)->url == NULL){
			continue;
		}
		if(str_match((FilterInfo + i)->url, url) == TRUE){
			if(tmp == NULL){
				//ソース変換
				tmp = SrcConv(buf, lstrlen(buf));
				if(tmp == NULL){
					break;
				}
				CRLFConv(tmp);
			}
			//フィルタの適用 (削除で繰り返す設定の場合は一致しなくなるまで適用する)
			if((((FilterInfo + i)->flag == 0 && (FilterInfo + i)->Repeat == TRUE) ?
				RepeatFilter(tmp, (FilterInfo + i)->string1, (FilterInfo + i)->string2, (FilterInfo + i)->IgnoreCase) :
				StrFilter(tmp, (FilterInfo + i)->string1, (FilterInfo + i)->string2,
				(FilterInfo + i)->flag, (FilterInfo + i)->IgnoreCase)) == FALSE){
				//抽出エラーは空にする設定
				if((FilterInfo + i)->flag == 1 && (FilterInfo + i)->ErrorEmptyBody == TRUE){
					*tmp = '\0';
					continue;
				}
				if((FilterInfo + i)->IgnoreError == FALSE){
					rc = FALSE;
				}
			}
		}
	}
	if(tmp != NULL){
		//変換した文字列は元より長くなることがある (Shift_JIS -> UTF-8 など)
		newbuf = (char *)GlobalAlloc(GMEM_FIXED, HeadSize + lstrlen(tmp) + 1);
		if(newbuf == NULL){
			GlobalFree(tmp);
			return FALSE;
		}
		CopyMemory(newbuf, *pbuf, HeadSize);
		lstrcpy(newbuf + HeadSize, tmp);
		GlobalFree(*pbuf);
		*pbuf = newbuf;
		GlobalFree(tmp);
		return rc;
	}
	return FALSE;
}


/******************************************************************************

	AllocItemStr

	文字列を確保してコピー

******************************************************************************/

static char *AllocItemStr(char *buf, char **ret)
{
	char *p, *r;
	char *EndPoint;

	if(*buf == '\0'){
		return buf;
	}

	//文字の区切り位置の取得 (LF だけの改行でも項目は行の終わりまで)
	for(EndPoint = buf; *EndPoint != '\t' && *EndPoint != '\r' && *EndPoint != '\n' && *EndPoint != '\0'; EndPoint++);

	*ret = (char *)LocalAlloc(LMEM_FIXED, EndPoint - buf + 2);
	if(*ret == NULL){
		return NULL;
	}
	p = buf;
	r = *ret;
	while(EndPoint > p){
		*(r++) = *(p++);
	}
	*r = '\0';
	return EndPoint;
}


/******************************************************************************

	ReadFilterFile

	フィルタの読み込み

******************************************************************************/

BOOL ReadFilterFile(char *cpath)
{
	HANDLE hFile;
	char *buf, *p;
	char path[PATH_BUFSIZE];
	DWORD fSizeLow, fSizeHigh;
	DWORD ret;
	long FileSize;
	int i;

	if(lstrlen(cpath) >= BUFSIZE){
		return FALSE;
	}
	lstrcpy(fpath, cpath);
	wsprintf(path, "%s\\%s", cpath, FILE_FILTER);

	/* ファイルを開く */
	hFile = CreateFile(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
	if(hFile == NULL || hFile == (HANDLE)-1){
		return FALSE;
	}
	/* 確保するサイズの取得 */
	fSizeLow = GetFileSize(hFile, &fSizeHigh);
	if(fSizeLow == 0xFFFFFFFF || fSizeHigh != 0 || fSizeLow >= 0x7FFFFFFF){
		CloseHandle(hFile);
		return FALSE;
	}
	FileSize = (long)fSizeLow;

	/* 読み取る領域の確保 */
	buf = (char *)LocalAlloc(LMEM_FIXED, (SIZE_T)fSizeLow + 1);
	if(buf == NULL){
		CloseHandle(hFile);
		return FALSE;
	}
	/* ファイルを読み込む */
	if(ReadFile(hFile, buf, fSizeLow, &ret, NULL) == FALSE){
		LocalFree(buf);
		CloseHandle(hFile);
		return FALSE;
	}
	CloseHandle(hFile);
	FileSize = (long)ret;
	*(buf + ret) = '\0';

	//行数のカウント (CR、LF のどちらでも区切り、最後の行に改行が無くても数える)
	FilterCount = 0;
	for(p = buf; *p != '\0'; ){
		for(; *p == '\r' || *p == '\n'; p++);
		if(*p == '\0'){
			break;
		}
		FilterCount++;
		for(; *p != '\0' && *p != '\r' && *p != '\n'; p++);
	}
	if(FilterCount == 0){
		LocalFree(buf);
		FilterInfo = NULL;
		return TRUE;
	}

	//フィルター情報の確保
	FilterInfo = (FILTER *)LocalAlloc(LPTR, sizeof(FILTER) * (FilterCount));
	if(FilterInfo == NULL){
		LocalFree(buf);
		return FALSE;
	}

	for(p = buf; *p == '\r' || *p == '\n'; p++);

	i = 0;
	while(*p != '\0' && i < FilterCount){
		if(*p == '#'){
			for(; *p != '\0' && *p != '\r' && *p != '\n'; p++);
			for(; *p == '\r' || *p == '\n'; p++);
			continue;
		}

		if(*p != '\t'){
			for(; *p != '\0' && *p != '\t' && *p != '\r' && *p != '\n'; p++){
				switch(*p)
				{
				//除去
				case 'D':
				case 'd':
				default:
					(FilterInfo + i)->flag = 0;
					break;

				//抽出
				case 'S':
				case 's':
					(FilterInfo + i)->flag = 1;
					break;

				//大文字と小文字を区別しない
				case 'C':
				case 'c':
					(FilterInfo + i)->IgnoreCase = TRUE;
					break;

				//エラー無視
				case 'I':
				case 'i':
					(FilterInfo + i)->IgnoreError = TRUE;
					break;

				//エラー時空にする (S 指定時)
				case 'E':
				case 'e':
					(FilterInfo + i)->ErrorEmptyBody = TRUE;
					break;

				//繰り返し
				case 'R':
				case 'r':
					(FilterInfo + i)->Repeat = TRUE;
					break;
				}
			}
		}

		if(*p == '\t'){
			p = AllocItemStr(++p, &(FilterInfo + i)->url);
			if(p == NULL) break;
		}

		if(*p == '\t'){
			p = AllocItemStr(++p, &(FilterInfo + i)->string1);
			if(p == NULL) break;
		}

		if(*p == '\t'){
			p = AllocItemStr(++p, &(FilterInfo + i)->string2);
			if(p == NULL) break;
		}

		for(; *p != '\0' && *p != '\r' && *p != '\n'; p++);
		for(; *p == '\r' || *p == '\n'; p++);
		i++;
	}
	FilterCount = i;

	LocalFree(buf);
	return TRUE;
}


/******************************************************************************

	FreeFilter

	フィルタ情報の解放

******************************************************************************/

void FreeFilter(void)
{
	int i;

	if(FilterInfo == NULL) return;

	for(i = 0; i < FilterCount; i++){
		if((FilterInfo + i)->url != NULL){
			LocalFree((FilterInfo + i)->url);
		}
		if((FilterInfo + i)->string1 != NULL){
			LocalFree((FilterInfo + i)->string1);
		}
		if((FilterInfo + i)->string2 != NULL){
			LocalFree((FilterInfo + i)->string2);
		}
	}
	LocalFree(FilterInfo);
	FilterInfo = NULL;
	FilterCount = 0;
}


/******************************************************************************

	FilterReload

	フィルタ再読み込みツール

******************************************************************************/

__declspec(dllexport) int CALLBACK FilterReload(HWND hWnd, struct TPITEM **ToolItemList,
													  int ToolItemListCnt, int type, int CheckType)
{
	char path[PATH_BUFSIZE];

	if(type == TOOL_EXEC_PORP){
		wsprintf(path, "%s\\%s", fpath, FILE_FILTER);
		return ExecItem(hWnd, path, NULL);
	}

	FreeFilter();
	ReadFilterFile(fpath);
	return 1;
}
/* End of source */
