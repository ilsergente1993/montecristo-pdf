//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef IFXInet_H
#define IFXInet_H

#include "IFXUnknown.h"
#include "IFXString.h"

IFXDEFINE_GUID(IID_IFXInet,
0xeff91d9, 0x11c2, 0x4e44, 0xb9, 0x7d, 0x95, 0x80, 0xbf, 0x8d, 0x7, 0xc5);

class IFXReadingCallback : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  GetURLCount(U32& rUrlCount) = 0;

	virtual IFXRESULT IFXAPI  GetURL(U32 url, IFXString& rUrl) = 0;

	virtual IFXRESULT IFXAPI  AcceptSuccess(U32 url, void* pData, U32 dataSize) = 0;

	virtual IFXRESULT IFXAPI  AcceptFailure(IFXRESULT errorCode) = 0;
};

class IFXInet : virtual public IFXUnknown
{
public:

	virtual IFXRESULT IFXAPI  GetConnectTimeout(U32& rConnectTimeout) = 0;

	virtual IFXRESULT IFXAPI  SetConnectTimeout(const U32 connectTimeout) = 0;

	virtual IFXRESULT IFXAPI  GetSendTimeout(U32& rSendTimeout) = 0;

	virtual IFXRESULT IFXAPI  SetSendTimeout(const U32 sendTimeout) = 0;

	virtual IFXRESULT IFXAPI  GetReceiveTimeout(U32& rReceiveTimeout) = 0;

	virtual IFXRESULT IFXAPI  SetReceiveTimeout(const U32 receiveTimeout) = 0;

	virtual IFXRESULT IFXAPI  InitiateRead(
									IFXCoreServices* pCoreServices,
									IFXReadingCallback* pReadingCallback) = 0;
};

#endif
