#ifndef _PREDICATES_H_
#define _PREDICATES_H_

#include "IFXResult.h"
#include "IFXDataTypes.h"

#define REAL F64

#ifdef __cplusplus
extern "C" {
#endif

REAL		orient2d(REAL *, REAL *, REAL *);
REAL		incircle(REAL *, REAL *, REAL *, REAL *);
IFXRESULT	exactinit();
void		exactcleanup();

#ifdef __cplusplus
}
#endif

#endif
