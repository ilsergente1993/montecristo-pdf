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

#ifndef IFXOSUtilities_h
#define IFXOSUtilities_h

#include "IFXDebug.h"

enum EIFXCPUFeature
{
	IFXCPUFeature_MMX,
	IFXCPUFeature_SSE,
	IFXCPUFeature_SSE2,
	IFXCPUFeature_SSE3
};

extern "C"
U16	IFXAPI_CALLTYPE IFXGetSystemDefaultLangID(void);

extern "C"
BOOL IFXAPI_CALLTYPE IFXOSCheckCPUFeature(EIFXCPUFeature feature);

extern "C"
void IFXAPI_CALLTYPE IFXOSInitialize( void );

extern "C"
void IFXAPI_CALLTYPE IFXOSUninitialize( void );

extern "C"
U32 IFXAPI_CALLTYPE IFXOSGetTime( void );

extern "C"
void IFXAPI_CALLTYPE IFXOSSleep( U32 milliseconds );

extern "C"
U32 IFXAPI_CALLTYPE IFXOSControlFP( U32 value, U32 mask );

#ifdef _DEBUG

extern "C"
IFXDebugLevel IFXAPI_CALLTYPE IFXOSGetDebugLevel( void );

extern "C"
void IFXAPI_CALLTYPE IFXOSOutputDebugString( const IFXCHAR* pMessage );

#endif

extern "C"
IFXRESULT IFXAPI_CALLTYPE IFXOSGetUtf8StrSize(
									const IFXCHAR* pWideCharString,
									U32* pUtf8StringSize );

extern "C"
IFXRESULT IFXAPI_CALLTYPE IFXOSConvertWideCharStrToUtf8(
									const IFXCHAR* pWideCharString,
									U8* pUtf8String,
									U32 utf8StringSize );

extern "C"
IFXRESULT IFXAPI_CALLTYPE	IFXOSGetWideCharStrSize(
									const U8* pUtf8String,
									U32* pWideCharStringSize );

extern "C"
IFXRESULT IFXAPI_CALLTYPE IFXOSConvertUtf8StrToWideChar(
									const U8* pUtf8String,
									IFXCHAR* pWideCharString,
									U32 wideCharStringSize );

extern "C"
U32 IFXAPI_CALLTYPE IFXOSDebugOutput(
									IFXCHAR* pMessage,
									IFXCHAR* pFile,
									U32 lineNum,
									IFXCHAR* pExpression );

extern "C"
IFXRESULT IFXAPI_CALLTYPE IFXSetDefaultLocale( void );

#endif
