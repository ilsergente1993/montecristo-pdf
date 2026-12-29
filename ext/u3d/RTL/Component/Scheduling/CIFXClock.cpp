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
//  CIFXClock.cpp
//
//  DESCRIPTION
//    This module defines the CIFXClock class.  It is used to...
//
//  NOTES
//
//***************************************************************************

#include "IFXSchedulerTypes.h"
#include "CIFXClock.h"
#include "IFXOSUtilities.h"

IFXRESULT IFXAPI_CALLTYPE CIFXClock_Factory(IFXREFIID riid, void ** ppv)
{
	CIFXClock *pObject = NULL;
	IFXRESULT rc = IFX_OK;
	BOOL allocated = FALSE;

	if (ppv == NULL)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		pObject = new CIFXClock();

		if (!pObject)
		{

			*ppv = NULL;
			rc = IFX_E_OUT_OF_MEMORY;
		}
	}

	if (IFXSUCCESS(rc))
		rc = pObject->QueryInterface(riid, ppv);

	if (rc != IFX_OK && allocated)
	{
		delete pObject;
		pObject = NULL;
	}

	return rc;
}

CIFXClock::CIFXClock()
{
	IFXOSInitialize();
	m_refcount = 0;
	m_initialized = FALSE;
	m_pCoreServices = NULL;
}

CIFXClock::~CIFXClock()
{
	IFXRELEASE(m_pCoreServices);

	IFXOSUninitialize();
}

U32 CIFXClock::AddRef()
{
	++m_refcount;
	return m_refcount;
}

U32 CIFXClock::Release()
{
	--m_refcount;
	if (m_refcount == 0) {
		delete this;
		return 0;
	}
	return m_refcount;
}

IFXRESULT CIFXClock::QueryInterface(IFXREFIID riid, void **ppv)
{
	IFXRESULT rc = IFX_OK;

	if (ppv == NULL)
	{
		rc = IFX_E_INVALID_POINTER;
	}
	else if (riid == IID_IFXUnknown)
	{
		*ppv = this;
		AddRef();
	}
	else if (riid == IID_IFXClock)
	{
		*ppv = (IFXClock*) this;
		AddRef();
	}
	else if (riid == IID_IFXSubject)
	{
		*ppv = (IFXSubject*) this;
		AddRef();
	}
	else
	{
		*ppv = NULL;
		rc = IFX_E_UNSUPPORTED;
	}

	return rc;
}

IFXRESULT CIFXClock::Initialize(IFXCoreServices *pCoreServices)
{
	IFXRESULT rc = IFX_OK;

	if (m_initialized)
		rc = IFX_E_ALREADY_INITIALIZED;
	else if (!pCoreServices)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		m_pCoreServices = pCoreServices;
		m_pCoreServices->AddRef();
	}

	if (IFXSUCCESS(rc))
	{
		m_initialized = TRUE;

		rc = Reset();
	}
	else
	{
		IFXRELEASE(m_pCoreServices);
	}

	return rc;
}

IFXRESULT CIFXClock::Reset()
{
	if (!m_initialized)
		return IFX_E_NOT_INITIALIZED;

	m_thisTime = IFXOSGetTime();

	m_running  = FALSE;
	m_autoflag = FALSE;
	m_paused   = FALSE;

	m_systemTime64 = 0;
	m_systemTime = 0;
	m_systemTimeOffset = m_thisTime;
	m_systemPause = 0;

	m_simulationTime64 = 0;
	m_simulationTime = 0;
	m_simulationTimeOffset = 0;
	m_simulationTimeDelta = 0;

	m_frameStart = 0;
	m_frameEnd = 0;

	m_currentFrame = 0;

	return IFX_OK;
}

void CIFXClock::NotifyPause(void)
{
	if (!m_initialized)
		return;

	SetRunning(FALSE);
	SetAuto(TRUE);
}

void CIFXClock::Update()
{
	if (!m_initialized)
		return;

	m_thisTime = IFXOSGetTime();

	if (m_paused)
	{
		m_paused = FALSE;

	}

	m_systemTime = m_thisTime - m_systemTimeOffset;
}

void CIFXClock::IncrementFrame()
{
	if (!m_initialized)
		return;

	if (m_autoflag && !m_running)
	{
		SetRunning(TRUE);
		m_autoflag = FALSE;
	}

	Update();

	if (m_running)
	{

		m_frameStart = m_frameEnd;

		m_frameEnd = m_systemTime - m_simulationTimeOffset;

		m_currentFrame++;
	}

	if (m_autoflag && m_running)
	{
		SetRunning(FALSE);
		m_autoflag = FALSE;
	}
}

void CIFXClock::JumpForward(U32 offset)
{
	if (!m_initialized)
		return;

	m_systemTime += offset;
	m_systemTimeOffset += offset;
}

void CIFXClock::AdvanceTo(U32 newTime)
{
	if (!m_initialized)
		return;

	IFXASSERT(newTime >= m_simulationTime);

	IFXASSERT(newTime <= m_frameEnd);

	if (m_running)
	{
		m_simulationTime = newTime;
		m_simulationTimeDelta = m_simulationTime - m_frameStart;
		PostChanges(IFX_CLOCK_NOTIFY_TIME_CHANGED);
	}
}

void CIFXClock::AdvanceToEnd()
{
	if (!m_initialized)
		return;

	if (m_running)
	{

		m_simulationTime = m_frameEnd;
		m_simulationTimeDelta = m_simulationTime - m_frameStart;
		PostChanges(IFX_CLOCK_NOTIFY_TIME_CHANGED);
	}
}

void CIFXClock::SetRunning(BOOL newstate)
{
	if (!m_initialized)
		return;

	Update();
	if (m_running && !newstate)
		m_systemPause = m_systemTime;
	else if (!m_running && newstate)
	{

		m_simulationTimeOffset += (m_systemTime - m_systemPause);
	}

	m_running = newstate;
	m_autoflag = FALSE;
}

void CIFXClock::SetAuto(BOOL newstate)
{
	if (!m_initialized)
		return;

	m_autoflag = newstate;
}

BOOL CIFXClock::IsRunning()
{
	if (!m_initialized)
		return FALSE;

	return m_running;
}

IFXRESULT CIFXClock::GetSystemTime64(IFXTime * pHigh, IFXTime * pLow)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		if (pHigh)
			*pHigh = m_systemTime64;
		if (pLow)
			*pLow = m_systemTime;
	}

	return rc;
}
U32 CIFXClock::GetSystemTime()
{
	if (!m_initialized)
		return 0;

	return m_systemTime;
}
IFXRESULT CIFXClock::GetSimulationTime64(IFXTime * pHigh, IFXTime * pLow)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		if (pHigh)
			*pHigh = m_simulationTime64;
		if (pLow)
			*pLow = m_simulationTime;
	}

	return rc;
}

U32 CIFXClock::GetSimulationTime()
{
	if (!m_initialized)
		return 0;

	return m_simulationTime;
}
U32 CIFXClock::GetSimulationTimeDelta()
{
	if (!m_initialized)
		return 0;

	return m_simulationTimeDelta;
}

U32 CIFXClock::GetCurrentFrame()
{
	if (!m_initialized)
		return 0;

	return m_currentFrame;
}
U32 CIFXClock::GetFrameStart()
{
	if (!m_initialized)
		return 0;

	return m_frameStart;
}
U32 CIFXClock::GetFrameEnd()
{
	if (!m_initialized)
		return 0;

	return m_frameEnd;
}
