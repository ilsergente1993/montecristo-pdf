/*
 * fnv - Fowler/Noll/Vo- hash code
 *
 * @(#) $Revision: 1.5 $
 * @(#) $Id: fnv.h,v 1.5 2003/10/03 20:35:52 chongo Exp $
 * @(#) $Source: /usr/local/src/cmd/fnv/RCS/fnv.h,v $
 *
 ***
 *
 * Fowler/Noll/Vo- hash
 *
 * The basis of this hash algorithm was taken from an idea sent
 * as reviewer comments to the IEEE POSIX P1003.2 committee by:
 *
 *      Phong Vo (http://www.research.att.com/info/kpv/)
 *      Glenn Fowler (http://www.research.att.com/~gsf/)
 *
 * In a subsequent ballot round:
 *
 *      Landon Curt Noll (http://www.isthe.com/chongo/)
 *
 * improved on their algorithm.  Some people tried this hash
 * and found that it worked rather well.  In an EMail message
 * to Landon, they named it the ``Fowler/Noll/Vo'' or FNV hash.
 *
 * FNV hashes are designed to be fast while maintaining a low
 * collision rate. The FNV speed allows one to quickly hash lots
 * of data while maintaining a reasonable collision rate.  See:
 *
 *      http://www.isthe.com/chongo/tech/comp/fnv/index.html
 *
 * for more details as well as other forms of the FNV hash.
 *
 ***
 *
 * NOTE: The FNV-0 historic hash is not recommended.  One should use
 *	 the FNV-1 hash instead.
 *
 * To use the 32 bit FNV-0 historic hash, pass FNV0_32_INIT as the
 * Fnv32_t hashval argument to fnv_32_buf() or fnv_32_str().
 *
 * To use the 64 bit FNV-0 historic hash, pass FNV0_64_INIT as the
 * Fnv64_t hashval argument to fnv_64_buf() or fnv_64_str().
 *
 * To use the recommended 32 bit FNV-1 hash, pass FNV1_32_INIT as the
 * Fnv32_t hashval argument to fnv_32_buf() or fnv_32_str().
 *
 * To use the recommended 64 bit FNV-1 hash, pass FNV1_64_INIT as the
 * Fnv64_t hashval argument to fnv_64_buf() or fnv_64_str().
 *
 * To use the recommended 32 bit FNV-1a hash, pass FNV1_32A_INIT as the
 * Fnv32_t hashval argument to fnv_32a_buf() or fnv_32a_str().
 *
 * To use the recommended 64 bit FNV-1a hash, pass FNV1_64A_INIT as the
 * Fnv64_t hashval argument to fnv_64a_buf() or fnv_64a_str().
 *
 ***
 *
 * Please do not copyright this code.  This code is in the public domain.
 *
 * LANDON CURT NOLL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
 * INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO
 * EVENT SHALL LANDON CURT NOLL BE LIABLE FOR ANY SPECIAL, INDIRECT OR
 * CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF
 * USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR
 * OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 *
 * By:
 *	chongo <Landon Curt Noll> /\oo/\
 *      http://www.isthe.com/chongo/
 *
 * Share and Enjoy!	:-)
 */

#if !defined(__FNV_H__)
#define __FNV_H__

typedef unsigned long Fnv32_t;

#define FNV0_32_INIT ((Fnv32_t)0)

#define FNV1_32_INIT ((Fnv32_t)0x811c9dc5)
#define FNV1_32A_INIT FNV1_32_INIT

#if 0

	#include "longlong.h"

	#if defined(HAVE_64BIT_LONG_LONG)
	typedef unsigned long long Fnv64_t;
	#else
	typedef struct {
		unsigned long w32[2];
	} Fnv64_t;
	#endif

	#if defined(HAVE_64BIT_LONG_LONG)
	#define FNV0_64_INIT ((Fnv64_t)0)
	#else
	extern const Fnv64_t fnv1_64_init;
	#define FNV0_64_INIT (fnv1_64_init)
	#endif

	#if defined(HAVE_64BIT_LONG_LONG)
	#define FNV1_64_INIT ((Fnv64_t)0xcbf29ce484222325ULL)
	#define FNV1_64A_INIT FNV1_64_INIT
	#else
	extern const Fnv64_t fnv1_64_init;
	extern const Fnv64_t fnv1_64a_init;
	#define FNV1_64_INIT (fnv1_64_init)
	#define FNV1_64A_INIT FNV1_64_INIT
	#endif
#endif

/*
 * hash_32 - 32 bit Fowler/Noll/Vo FNV-1a hash code
 *
 * @(#) $Revision: 1.1 $
 * @(#) $Id: hash_32a.c,v 1.1 2003/10/03 20:38:53 chongo Exp $
 * @(#) $Source: /usr/local/src/cmd/fnv/RCS/hash_32a.c,v $
 *
 ***
 *
 * Fowler/Noll/Vo hash
 *
 * The basis of this hash algorithm was taken from an idea sent
 * as reviewer comments to the IEEE POSIX P1003.2 committee by:
 *
 *      Phong Vo (http://www.research.att.com/info/kpv/)
 *      Glenn Fowler (http://www.research.att.com/~gsf/)
 *
 * In a subsequent ballot round:
 *
 *      Landon Curt Noll (http://www.isthe.com/chongo/)
 *
 * improved on their algorithm.  Some people tried this hash
 * and found that it worked rather well.  In an EMail message
 * to Landon, they named it the ``Fowler/Noll/Vo'' or FNV hash.
 *
 * FNV hashes are designed to be fast while maintaining a low
 * collision rate. The FNV speed allows one to quickly hash lots
 * of data while maintaining a reasonable collision rate.  See:
 *
 *      http://www.isthe.com/chongo/tech/comp/fnv/index.html
 *
 * for more details as well as other forms of the FNV hash.
 ***
 *
 * To use the recommended 32 bit FNV-1a hash, pass FNV1_32A_INIT as the
 * Fnv32_t hashval argument to fnv_32a_buf() or fnv_32a_str().
 *
 ***
 *
 * Please do not copyright this code.  This code is in the public domain.
 *
 * LANDON CURT NOLL DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
 * INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO
 * EVENT SHALL LANDON CURT NOLL BE LIABLE FOR ANY SPECIAL, INDIRECT OR
 * CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF
 * USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR
 * OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 *
 * By:
 *	chongo <Landon Curt Noll> /\oo/\
 *      http://www.isthe.com/chongo/
 *
 * Share and Enjoy!	:-)
 */

#include <stdlib.h>

#if 1
	#include "IFXDataTypes.h"
#else
	#include "fnv.h"
#endif

#if 1

#define	NO_FNV_GCC_OPTIMIZATION	TRUE
#endif

#define FNV_32_PRIME ((Fnv32_t)0x01000193)

#if 0

	Fnv32_t
	fnv_32a_buf(void *buf, size_t len, Fnv32_t hval)
	{
		unsigned char *bp = (unsigned char *)buf;
		unsigned char *be = bp + len;

		while (bp < be) {

		hval ^= (Fnv32_t)*bp++;

		#if defined(NO_FNV_GCC_OPTIMIZATION)
		hval *= FNV_32_PRIME;
		#else
		hval += (hval<<1) + (hval<<4) + (hval<<7) + (hval<<8) + (hval<<24);
		#endif
		}

		return hval;
	}
#endif

#if 1
IFXFORCEINLINE
Fnv32_t	fnv_32_str_with_hash_size(
			char*		str,
			Fnv32_t		hval,
			Fnv32_t		hcount )
#else
Fnv32_t
fnv_32a_str(char *str, Fnv32_t hval)
#endif
{

	#if 1
	if ( hcount ) {
	#endif

		unsigned char *s = (unsigned char *)str;

		while (*s) {

		hval ^= (Fnv32_t)*s++;

		#if defined(NO_FNV_GCC_OPTIMIZATION)
		hval *= FNV_32_PRIME;
		#else
		hval += (hval<<1) + (hval<<4) + (hval<<7) + (hval<<8) + (hval<<24);
		#endif
		}

		#if 1
		hval %= hcount;
		#endif

	#if 1
	}
	#endif

    return hval;
}

#if 0

	extern Fnv32_t fnv_32_buf(void *buf, size_t len, Fnv32_t hashval);
	extern Fnv32_t fnv_32_str(char *buf, Fnv32_t hashval);
	extern Fnv64_t fnv_64_buf(void *buf, size_t len, Fnv64_t hashval);
	extern Fnv64_t fnv_64_str(char *buf, Fnv64_t hashval);
	extern Fnv32_t fnv_32a_buf(void *buf, size_t len, Fnv32_t hashval);
	extern Fnv32_t fnv_32a_str(char *buf, Fnv32_t hashval);
	extern Fnv64_t fnv_64a_buf(void *buf, size_t len, Fnv64_t hashval);
	extern Fnv64_t fnv_64a_str(char *buf, Fnv64_t hashval);
#endif

#endif
