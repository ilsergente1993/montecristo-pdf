//***************************************************************************
//
//  Copyright (c) 2004 - 2006 Intel Corporation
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

#ifndef CIFXTaskCallback_H
#define CIFXTaskCallback_H

#include "IFXTaskCallback.h"

class CIFXTaskCallback : public IFXTaskCallback
{
public:

	U32 IFXAPI 			AddRef ();
	U32 IFXAPI 			Release ();
	IFXRESULT IFXAPI 	QueryInterface ( IFXREFIID	interfaceId,
											void**		ppInterface );

	IFXRESULT	IFXAPI	Execute( IFXTaskData*	pTaskData );

	IFXTaskCallbackFunction* IFXAPI GetFunction() const;
	void	IFXAPI	SetFunction( IFXTaskCallbackFunction*	pCallbackFunction );

	friend IFXRESULT IFXAPI_CALLTYPE CIFXTaskCallback_Factory(
												IFXREFIID	interfaceId,
												void**		ppInterface );
private:

			CIFXTaskCallback();
	virtual	~CIFXTaskCallback();

	U32						 m_refCount;
	IFXTaskCallbackFunction* m_pCallbackFunction;
};

#endif
