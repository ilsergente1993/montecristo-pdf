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
//
//	CIFXPerformanceTimer.cpp
//
//	DESCRIPTION
//		Implementation for the Timer component.
//
//	NOTES
//      None.
//
//***************************************************************************
#include "CIFXPerformanceTimer.h"
#include "IFXOSUtilities.h"

static CIFXPerformanceTimer	*gs_pSingleton	= NULL;

CIFXPerformanceTimer::CIFXPerformanceTimer()
{
	U32	uIndex;
	m_uRefCount = 0;

	for(uIndex=0; uIndex<PERFORMANCE_TIMER_NUMBER_OF_TIMERS; uIndex++) {
		m_uTimeElapsed[uIndex]=0;
		bRunning[uIndex]=FALSE;
	}

	gs_pSingleton	= this;
}

CIFXPerformanceTimer::~CIFXPerformanceTimer()
{

	gs_pSingleton	= NULL;
}

U32 CIFXPerformanceTimer::AddRef()
{
	return ++m_uRefCount;
}

U32 CIFXPerformanceTimer::Release()
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT CIFXPerformanceTimer::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXPerformanceTimer ||
			 interfaceId == IID_IFXUnknown )
			*ppInterface = ( IFXPerformanceTimer* ) this;
		else
		{
			*ppInterface = NULL;

			result = IFX_E_UNSUPPORTED;
		}

		if ( IFXSUCCESS( result ) )
			( ( IFXUnknown* ) *ppInterface )->AddRef();
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}

IFXRESULT CIFXPerformanceTimer::StartTimer(U32 uTimerID)
{
	bRunning[uTimerID]=TRUE;

	uCounterBegin[uTimerID] = IFXOSGetTime();
	return IFX_OK;
}

IFXRESULT CIFXPerformanceTimer::StopTimer(U32 uTimerID)
{
	if(bRunning[uTimerID]==FALSE) {
		m_uTimeElapsed[uTimerID]=0;
		return IFX_OK;
	}

	uCounterEnd[uTimerID] = IFXOSGetTime();

	if(uCounterEnd[uTimerID]<uCounterBegin[uTimerID]) {
		m_uTimeElapsed[uTimerID] = uCounterBegin[uTimerID] - uCounterEnd[uTimerID];
	} else
		m_uTimeElapsed[uTimerID] = uCounterEnd[uTimerID] - uCounterBegin[uTimerID];

	bRunning[uTimerID]=FALSE;

	return IFX_OK;
}

IFXRESULT CIFXPerformanceTimer::GetElapsed(U32 uTimerID, U32& uTimeElapsed)
{
	if(bRunning[uTimerID]==FALSE) {
		uTimeElapsed = m_uTimeElapsed[uTimerID];
		return IFX_OK;
	}

	uCounterEnd[uTimerID] = IFXOSGetTime();

	if(uCounterEnd[uTimerID]<uCounterBegin[uTimerID]) {
		uTimeElapsed = uCounterBegin[uTimerID] - uCounterEnd[uTimerID];
	} else
		uTimeElapsed = uCounterEnd[uTimerID] - uCounterBegin[uTimerID];

	return IFX_OK;
}

IFXRESULT IFXAPI_CALLTYPE CIFXPerformanceTimer_Factory( IFXREFIID	interfaceId,
										void**		ppInterface )
{
	IFXRESULT	result;

	if ( ppInterface )
	{

		if ( gs_pSingleton )
		{

			result = gs_pSingleton->QueryInterface( interfaceId, ppInterface );
		}
		else
		{

			CIFXPerformanceTimer	*pComponent	= new CIFXPerformanceTimer;

			if ( pComponent )
			{

				pComponent->AddRef();

				result = pComponent->QueryInterface( interfaceId, ppInterface );

				pComponent->Release();
			}
			else
				result = IFX_E_OUT_OF_MEMORY;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	return result;
}
