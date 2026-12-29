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

#ifndef IFXInternetSessionX_H
#define IFXInternetSessionX_H

#include "IFXSocketStream.h"

class IFXInternetConnectionX;

class IFXInternetSessionX
{
public:

	IFXInternetSessionX();
	~IFXInternetSessionX();

	IFXRESULT Close();

	void OpenX( I8* pUrl );

	void OpenX(const IFXCHAR* pUrl );

	IFXRESULT Read( U8* pBuffer, U32 numberOfBytesToRead, U32* pNumberOfBytesRead );

	IFXRESULT SetOptions( U32 option, const I8* pBuffer, I32 bufferLength );

	IFXRESULT GetOptions( U32 option, I8* pBuffer, I32* pBufferLength );

private:
	IFXInternetConnectionX* m_pConnection;
};

#endif
