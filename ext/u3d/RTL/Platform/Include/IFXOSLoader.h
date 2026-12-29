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

#ifndef IFXOSLoader_H
#define IFXOSLoader_H

#include "IFXAPI.h"
#include "IFXResult.h"
#include "IFXString.h"

typedef IFXRESULT (*IFXOSFUNC)();

extern "C"
IFXHANDLE IFXAPI IFXLoadLibrary( const IFXCHAR* pFileName );

extern "C"
IFXHANDLE IFXAPI IFXLoadCoreLibrary();

extern "C"
IFXHANDLE IFXAPI IFXLoadOpenGLLibrary();

extern "C"
IFXRESULT IFXAPI IFXOSGetCoreLibraryPath( IFXString* pPath );

extern "C"
IFXOSFUNC IFXAPI IFXGetAddress( const IFXHANDLE handle, const char* pFuncName );

extern "C"
IFXRESULT IFXAPI IFXReleaseLibrary( const IFXHANDLE handle );

extern "C"
FILE* IFXAPI IFXOSFileOpen(const wchar_t *filename, const wchar_t *mode);

#endif
