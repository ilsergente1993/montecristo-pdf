//***************************************************************************
//
//  Copyright (c) 1999 - 2006 Intel Corporation
//
//  Licensed under the Apache License, Version 2.0 (the "License");
//  you may not use this file except in compliance with the License.
//  You may obtain a copy of the License at
//
//     http://www.apache.org/licenses/LICENSE-2.0
//
//  Unless required by applicable law or agreed to in writing, software
//  distributed under the License is distributed on an "AS IS" BASIS,
//  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
//  See the License for the specific language governing permissions and
//  limitations under the License.
//
//***************************************************************************

#ifndef IFXOSDebug_h
#define IFXOSDebug_h

#include "IFXAPI.h"
#include "IFXResult.h"

enum IFXDebugLevel
{
  IFXDEBUG_NOTHING,

  IFXDEBUG_ERROR,
  IFXDEBUG_WARNING,
  IFXDEBUG_MESSAGE,
#ifdef _DEBUG
  IFXDEBUG_DEFAULT  = IFXDEBUG_MESSAGE
#else
  IFXDEBUG_DEFAULT  = IFXDEBUG_NOTHING
#endif
};

#define _stringer(n) L ## #n
#define _stringexpand(n) _stringer(n)
#define __THISLINE__ _stringexpand(__LINE__)

#define WIDEN2(x) L ## x
#define WIDEN(x) WIDEN2(x)
#define __WFILE__ WIDEN(__FILE__)

#ifdef _DEBUG

extern "C"
{
    void IFXAPI IFXDebugAssertBox(  const char *exp,  const char* file, unsigned int line,
                                    const char *msg,  int box,    int log             );

void    IFXAPI IFXDebugStartUp ( void );
void    IFXAPI IFXDebugShutDown( void );

I32     IFXAPI IFXDebugTraceCustom(    const U32       component,
                      const IFXDebugLevel debugLevel,
                      const IFXCHAR*       pFormatString,
                    ... );

I32     IFXAPI IFXDebugTraceGeneric(   const IFXCHAR*             pFormatString, ... );
}

#define IFXDEBUG_STARTUP() IFXDebugStartUp()

#define IFXDEBUG_SHUTDOWN() IFXDebugShutDown()

#define IFXTRACE_GENERIC ::IFXDebugTraceGeneric

#define IFXTRACE_CUSTOM ::IFXDebugTraceCustom

#define IFXASSERTBOXEX( exp, message, box, log )        \
{                                                       \
    if( !(exp) )                                        \
        IFXDebugAssertBox( #exp, __FILE__, __LINE__, message, box, log );   \
}

#else

inline void IFXDebugTraceCustom( ... )  { }
inline void IFXDebugTraceGeneric( ... ) { }

#define IFXASSERTBOXEX( exp, message, box, log )

#define IFXDEBUG_STARTUP()
#define IFXDEBUG_SHUTDOWN()
#define IFXTRACE_GENERIC 1 ? ( ( void ) 0 ) : ::IFXDebugTraceGeneric
#define IFXTRACE_CUSTOM 1 ? ( ( void ) 0 ) : ::IFXDebugTraceCustom

#endif

#define IFXRETURN( result )     return result
#define IFXASSERTBOX( a, b )    IFXASSERTBOXEX( a, b, TRUE, TRUE )
#define IFXASSERT( condition )  IFXASSERTBOXEX( condition, "Assertion Failed!", TRUE, TRUE )

#endif
