#ifndef IFXSafeFileURL_h
#define IFXSafeFileURL_h

#include "IFXString.h"
#include <string>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <sys/types.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <wchar.h>
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#else
#include <limits.h>
#endif

enum IFXSafeURLStatus {
	IFX_SAFEURL_OK = 0,
	IFX_SAFEURL_NO_BASE,
	IFX_SAFEURL_SYNTAX,
	IFX_SAFEURL_BAD_TYPE,
	IFX_SAFEURL_NOT_FOUND,
	IFX_SAFEURL_OUTSIDE,
	IFX_SAFEURL_NOT_REGULAR,
	IFX_SAFEURL_TOO_BIG
};

#define IFX_SAFEURL_MAX_REL   1024
#define IFX_SAFEURL_MAX_BASE  4096

static inline bool IFXSafeURLSyntaxOK(const IFXCHAR* rel)
{
	if (!rel) return false;
	size_t n = wcslen(rel);
	if (n == 0 || n > IFX_SAFEURL_MAX_REL) return false;
	if (rel[0] == L'/') return false;
	size_t compStart = 0;
	for (size_t i = 0; i <= n; ++i) {
		IFXCHAR c = rel[i];
		if (i < n) {
			if (c < 0x20 || c == 0x7f) return false;
			if (c >= 0xD800 && c <= 0xDFFF) return false;
			switch (c) {
			case L':': case L'\\': case L'<': case L'>': case L'"': case L'|': case L'?': case L'*':
				return false;
			default: break;
			}
		}
		if (i == n || c == L'/') {
			size_t len = i - compStart;
			if (len == 0) return false;
			const IFXCHAR* comp = rel + compStart;
			if (len == 1 && comp[0] == L'.') return false;
			if (len == 2 && comp[0] == L'.' && comp[1] == L'.') return false;
			if (comp[len - 1] == L'.' || comp[len - 1] == L' ') return false;
			compStart = i + 1;
		}
	}
	return true;
}

static inline bool IFXSafeURLExtOK(const IFXCHAR* rel, const char* allowed)
{
	if (!allowed) return true;
	const IFXCHAR* lastSlash = wcsrchr(rel, L'/');
	const IFXCHAR* name = lastSlash ? lastSlash + 1 : rel;
	const IFXCHAR* dot = wcsrchr(name, L'.');
	if (!dot || dot == name) return false;
	std::string ext;
	for (const IFXCHAR* p = dot + 1; *p; ++p) {
		IFXCHAR c = *p;
		if (c >= L'A' && c <= L'Z') c = c - L'A' + L'a';
		if (c > 0x7e) return false;
		ext.push_back((char)c);
	}
	if (ext.empty()) return false;
	const char* a = allowed;
	while (*a) {
		while (*a == ' ') ++a;
		const char* e = a;
		while (*e && *e != ' ') ++e;
		if ((size_t)(e - a) == ext.size() && memcmp(a, ext.data(), ext.size()) == 0) return true;
		a = e;
	}
	return false;
}

#ifdef _WIN32

static inline bool IFXSafeURLWinNameOK(const IFXCHAR* rel)
{
	size_t n = wcslen(rel);
	size_t compStart = 0;
	for (size_t i = 0; i <= n; ++i) {
		if (i == n || rel[i] == L'/') {
			size_t len = i - compStart;
			const IFXCHAR* comp = rel + compStart;
			size_t baseLen = len;
			for (size_t k = 0; k < len; ++k) {
				if (comp[k] == L'.') { baseLen = k; break; }
			}
			if (baseLen == 3 || baseLen == 4) {
				IFXCHAR up[5];
				for (size_t k = 0; k < baseLen; ++k) {
					IFXCHAR c = comp[k];
					up[k] = (c >= L'a' && c <= L'z') ? (IFXCHAR)(c - L'a' + L'A') : c;
				}
				up[baseLen] = 0;
				if (baseLen == 3 &&
						(wcscmp(up, L"CON") == 0 || wcscmp(up, L"NUL") == 0 ||
						 wcscmp(up, L"AUX") == 0 || wcscmp(up, L"PRN") == 0))
					return false;
				if (baseLen == 4 && up[3] >= L'1' && up[3] <= L'9') {
					IFXCHAR pfx[4] = { up[0], up[1], up[2], 0 };
					if (wcscmp(pfx, L"COM") == 0 || wcscmp(pfx, L"LPT") == 0) return false;
				}
			}
			compStart = i + 1;
		}
	}
	return true;
}

static inline bool IFXWinFinalPath(HANDLE h, std::wstring& out)
{
	wchar_t buf[32768];
	DWORD cap = (DWORD)(sizeof(buf) / sizeof(buf[0]) - 1);
	DWORD len = GetFinalPathNameByHandleW(h, buf, cap, FILE_NAME_NORMALIZED | VOLUME_NAME_DOS);
	if (len == 0 || len >= cap) return false;
	buf[len] = 0;
	std::wstring s(buf);
	static const wchar_t uncPrefix[] = L"\\\\?\\UNC\\";
	static const wchar_t dosPrefix[] = L"\\\\?\\";
	size_t uncLen = wcslen(uncPrefix), dosLen = wcslen(dosPrefix);
	if (s.size() >= uncLen && _wcsnicmp(s.c_str(), uncPrefix, uncLen) == 0)
		s = L"\\\\" + s.substr(uncLen);
	else if (s.size() >= dosLen && _wcsnicmp(s.c_str(), dosPrefix, dosLen) == 0)
		s = s.substr(dosLen);
	if (s.empty()) return false;
	out = s;
	return true;
}

static inline bool IFXWinRealPath(const std::wstring& path, std::wstring& out)
{
	HANDLE h = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES,
			FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
			OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS, NULL);
	if (h == INVALID_HANDLE_VALUE) return false;
	bool ok = IFXWinFinalPath(h, out);
	CloseHandle(h);
	return ok;
}
#endif

#ifndef _WIN32

static inline bool IFXSafeURLToUtf8(const IFXCHAR* w, size_t maxChars, std::string& out)
{
	out.clear();
	if (!w) return false;
	size_t n = wcslen(w);
	if (n > maxChars) return false;
	for (size_t i = 0; i < n; ++i) {
		unsigned long c = (unsigned long)w[i];
		if (c < 0x80) out.push_back((char)c);
		else if (c < 0x800) { out.push_back((char)(0xC0 | (c >> 6))); out.push_back((char)(0x80 | (c & 0x3F))); }
		else if (c < 0x10000) {
			if (c >= 0xD800 && c <= 0xDFFF) return false;
			out.push_back((char)(0xE0 | (c >> 12))); out.push_back((char)(0x80 | ((c >> 6) & 0x3F))); out.push_back((char)(0x80 | (c & 0x3F)));
		} else if (c < 0x110000) {
			out.push_back((char)(0xF0 | (c >> 18))); out.push_back((char)(0x80 | ((c >> 12) & 0x3F)));
			out.push_back((char)(0x80 | ((c >> 6) & 0x3F))); out.push_back((char)(0x80 | (c & 0x3F)));
		} else return false;
	}
	return true;
}
#endif

static inline IFXSafeURLStatus IFXResolveSafeReference(const IFXString& baseURL, const IFXString& relURL,
		const char* allowedExts, U64 maxBytes, IFXString& outPath)
{
	const IFXCHAR* wbase = baseURL.Raw();
	const IFXCHAR* wrel = relURL.Raw();
	if (!wbase || wbase[0] == 0 || wcslen(wbase) > IFX_SAFEURL_MAX_BASE) return IFX_SAFEURL_NO_BASE;
	if (!IFXSafeURLSyntaxOK(wrel)) return IFX_SAFEURL_SYNTAX;
	if (!IFXSafeURLExtOK(wrel, allowedExts)) return IFX_SAFEURL_BAD_TYPE;

#ifdef _WIN32
	if (!IFXSafeURLWinNameOK(wrel)) return IFX_SAFEURL_SYNTAX;

	wchar_t* fullBase = _wfullpath(NULL, wbase, 0);
	if (!fullBase) return IFX_SAFEURL_NO_BASE;
	std::wstring base(fullBase);
	free(fullBase);

	std::wstring baseReal;
	if (!IFXWinRealPath(base, baseReal)) return IFX_SAFEURL_NO_BASE;
	DWORD baseAttr = GetFileAttributesW(baseReal.c_str());
	if (baseAttr == INVALID_FILE_ATTRIBUTES || !(baseAttr & FILE_ATTRIBUTE_DIRECTORY)) return IFX_SAFEURL_NO_BASE;
	while (baseReal.size() > 3 && (baseReal.back() == L'\\' || baseReal.back() == L'/')) baseReal.pop_back();

	std::wstring cand = baseReal;
	if (cand.empty() || cand.back() != L'\\') cand.push_back(L'\\');
	for (const IFXCHAR* p = wrel; *p; ++p) cand.push_back(*p == L'/' ? L'\\' : *p);

	std::wstring real;
	if (!IFXWinRealPath(cand, real)) return IFX_SAFEURL_NOT_FOUND;

	std::wstring prefix = baseReal;
	if (prefix.empty() || prefix.back() != L'\\') prefix.push_back(L'\\');
	if (real.size() <= prefix.size() || _wcsnicmp(real.c_str(), prefix.c_str(), prefix.size()) != 0) return IFX_SAFEURL_OUTSIDE;

	struct _stat64 st;
	if (_wstat64(real.c_str(), &st) != 0) return IFX_SAFEURL_NOT_FOUND;
	if (!(st.st_mode & _S_IFREG)) return IFX_SAFEURL_NOT_REGULAR;
	if ((U64)st.st_size > maxBytes) return IFX_SAFEURL_TOO_BIG;
	outPath = IFXString(real.c_str());
	return IFX_SAFEURL_OK;
#else
	std::string baseU8, relU8;
	if (!IFXSafeURLToUtf8(wbase, IFX_SAFEURL_MAX_BASE, baseU8)) return IFX_SAFEURL_NO_BASE;
	if (!IFXSafeURLToUtf8(wrel, IFX_SAFEURL_MAX_REL, relU8)) return IFX_SAFEURL_SYNTAX;

	char* rb = realpath(baseU8.c_str(), NULL);
	if (!rb) return IFX_SAFEURL_NO_BASE;
	std::string baseReal(rb);
	free(rb);
	struct stat bst;
	if (stat(baseReal.c_str(), &bst) != 0 || !S_ISDIR(bst.st_mode)) return IFX_SAFEURL_NO_BASE;
	std::string prefix = baseReal;
	if (prefix.empty() || prefix[prefix.size() - 1] != '/') prefix.push_back('/');

	std::string cand = prefix + relU8;
	char* rc = realpath(cand.c_str(), NULL);
	if (!rc) return IFX_SAFEURL_NOT_FOUND;
	std::string real(rc);
	free(rc);
	if (real.size() <= prefix.size() || real.compare(0, prefix.size(), prefix) != 0) return IFX_SAFEURL_OUTSIDE;
	struct stat st;
	if (stat(real.c_str(), &st) != 0) return IFX_SAFEURL_NOT_FOUND;
	if (!S_ISREG(st.st_mode)) return IFX_SAFEURL_NOT_REGULAR;
	if ((U64)st.st_size > maxBytes) return IFX_SAFEURL_TOO_BIG;
	outPath = IFXString(real.c_str());
	return IFX_SAFEURL_OK;
#endif
}

#endif
