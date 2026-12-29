#include <wchar.h>
#include <wctype.h>
#include "wcmatch.h"

int _wc_specialchar(int ch)
{
    if (ch=='*' || ch=='?' || ch=='\\') return 1;
    return 0;
}

const wchar_t *_wc_ci_strchr(const wchar_t *string, wchar_t ch, int icase)
{
    const wchar_t *sptr;
    if (icase==0) return wcschr(string,ch);
    ch=towupper(ch);
    for (sptr=string;*sptr!=0;sptr++)
        if(ch==(wchar_t)towupper(*sptr)) return sptr;
    return 0;
}

int WCPossible(const wchar_t *string, const wchar_t *wildcard, int icase)
{
    const wchar_t *wptr;
    for (wptr=wildcard;*wptr;wptr++) {
        if (_wc_specialchar(*wptr)) continue;
        if (_wc_ci_strchr(string,*wptr,icase)==0) return 0;
    }
    return 1;
}

int _equal_chars(int ch1, int ch2, int icase)
{
    return (icase?(toupper(ch1)==toupper(ch2)):(ch1==ch2));
}

const wchar_t * _wc_match(const wchar_t *sptr, const wchar_t *wild, int icase)
{
    const wchar_t *tptr,*result;
    if (*wild==0) return sptr;
    if (*sptr==0) return 0;
    while ((*sptr && *wild) && ((_equal_chars(*sptr,*wild,icase) &&
        !_wc_specialchar(*wild))
        || (*wild=='\\' && _equal_chars(*sptr,*(wild+1),icase)) || *wild=='?')) {
        sptr++;
        if (*wild=='\\') wild+=2;
            else wild++;
    }
    while (*sptr==0 && *wild=='*') wild++;
    if (*wild=='*')
        for (tptr=sptr+wcslen(sptr)-1;tptr>=sptr;tptr--) {
            result=_wc_match(tptr,wild+1,icase);
            if (result) return result;
        }
    if (*wild==0) return sptr-1;
    if (!_equal_chars(*wild,*sptr,icase)) return 0;
    return (wchar_t *)-1;
}

int WCMatchPos(const wchar_t *string, const wchar_t *wildcard, const wchar_t **begin, const wchar_t **end, int icase)
{
    const wchar_t *sptr;
    if (!WCPossible(string, wildcard, icase)) return 0;
    *begin=NULL; *end=NULL;
    for (sptr=(wchar_t*)string;*sptr;sptr++) {
        if ((*end=_wc_match(sptr,wildcard,icase))!=0) {
            *begin=sptr;
            return((sptr-(wchar_t*)string)+1);
        }
    }
    *begin=NULL;
    *end=NULL;
    return 0;
}

int WCMatch(const wchar_t *string, const wchar_t *wildcard, int icase)
{
    const wchar_t *beg, *end;
    return WCMatchPos(string,wildcard,&beg,&end,icase);
}
