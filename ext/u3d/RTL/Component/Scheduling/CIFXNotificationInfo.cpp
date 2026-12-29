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

#include "CIFXNotificationInfo.h"
#include "IFXTaskManager.h"

IFXRESULT IFXAPI_CALLTYPE CIFXNotificationInfo_Factory(IFXREFIID riid, void** ppv)
{
	CIFXNotificationInfo *pObject;

	if (ppv == NULL)
		return IFX_E_INVALID_POINTER;

	BOOL allocated = FALSE;
	pObject = new CIFXNotificationInfo();

	if (!pObject)
	{

		*ppv = NULL;
		return IFX_E_OUT_OF_MEMORY;
	}

	IFXRESULT rc = pObject->QueryInterface(riid, ppv);

	if (rc != IFX_OK && allocated)
	{
		delete pObject;
		pObject = NULL;
	}
	return rc;
}

CIFXNotificationInfo::CIFXNotificationInfo()
{
	m_refcount = 0;
	m_initialized = FALSE;

	m_pCoreServices = NULL;
	m_pOrigin = NULL;
	m_pNotificationData = NULL;
	m_pUserData = NULL;
	m_pTaskManager = NULL;
	m_taskHandle = IFXTASK_HANDLE_INVALID;

	m_type          = IFXNotificationType_Nil;
	m_id            = IFXNotificationId_Nil;
	m_keyFilter     = 0;
	m_bitFilter     = 0;
	m_pObjectFilter = NULL;
	m_time          = 0;

}

CIFXNotificationInfo::~CIFXNotificationInfo()
{
	IFXRELEASE(m_pCoreServices);
	IFXRELEASE(m_pOrigin);
	IFXRELEASE(m_pTaskManager);

	IFXRELEASE(m_pObjectFilter);
}

U32 CIFXNotificationInfo::AddRef()
{
	++m_refcount;
	return m_refcount;
}

U32 CIFXNotificationInfo::Release()
{
	--m_refcount;
	if (m_refcount == 0) {
		delete this;
		return 0;
	}
	return m_refcount;
}

IFXRESULT CIFXNotificationInfo::QueryInterface(IFXREFIID riid, void **ppv)
{
	IFXRESULT rc = IFX_OK;

	if (ppv == NULL)
	{
		rc = IFX_E_INVALID_POINTER;
	}
	else if (riid == IID_IFXUnknown)
	{
		*ppv = (IFXUnknown*)this;
		AddRef();
	}
	else if (riid == IID_IFXNotificationInfo)
	{
		*ppv = (IFXNotificationInfo*) this;
		AddRef();
	}
	else
	{
		*ppv = NULL;
		rc = IFX_E_UNSUPPORTED;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::Initialize(IFXCoreServices * pCoreServices)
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
		m_initialized = TRUE;
	else
	{
		IFXRELEASE(m_pCoreServices);
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetOrigin(IFXUnknown * pObject)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pObject)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		IFXRELEASE(m_pOrigin);
		m_pOrigin = pObject;
		if (m_pOrigin)
			m_pOrigin->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetOrigin(IFXUnknown ** ppObject)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppObject)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*ppObject = m_pOrigin;
		if (*ppObject)
			(*ppObject)->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetNotificationData(void * pData)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
		m_pNotificationData = pData;

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetNotificationData(void ** ppData)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppData)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
		*ppData = m_pNotificationData;

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetType(IFXNotificationType type)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_type = type;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetType(IFXNotificationType *pType)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pType)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pType = m_type;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetId(IFXNotificationId id)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_id = id;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetId(IFXNotificationId *pId)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pId)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pId = m_id;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetName(IFXString name)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_name = name;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetName(IFXString &name)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		name = m_name;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetKeyFilter(U32 keyFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_keyFilter = keyFilter;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetKeyFilter(U32 *pKeyFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pKeyFilter)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pKeyFilter = m_keyFilter;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetBitFilter(U32 bitFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_bitFilter = bitFilter;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetBitFilter(U32 *pBitFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pBitFilter)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pBitFilter = m_bitFilter;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetObjectFilter(IFXUnknown * pObjectFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		IFXRELEASE(m_pObjectFilter);
		m_pObjectFilter = pObjectFilter;
		if (m_pObjectFilter)
			m_pObjectFilter->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetObjectFilter(IFXUnknown ** ppObjectFilter)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppObjectFilter)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*ppObjectFilter = m_pObjectFilter;
		if (*ppObjectFilter)
			(*ppObjectFilter)->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetCoreServices(IFXCoreServices ** ppCoreServices)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppCoreServices)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*ppCoreServices = m_pCoreServices;
		if (*ppCoreServices)
			(*ppCoreServices)->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetTime(U32 time)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_time = time;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetTime(U32 *pTime)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pTime)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pTime = m_time;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::MatchPattern(IFXTaskData * pPattern, BOOL * pResult)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pResult)
		rc = IFX_E_INVALID_POINTER;

	IFXNotificationInfo * pNotificationInfo = NULL;

	BOOL match = TRUE;

	IFXNotificationId id = IFXNotificationId_Nil;
	IFXNotificationType type = IFXNotificationType_Nil;
	U32 keyFilter = 0;
	U32 bitFilter = 0;
	IFXUnknown * pObjectFilter = NULL;

	if (pPattern)
	{
		if (IFXSUCCESS(rc))
		{
			rc = pPattern->QueryInterface(IID_IFXNotificationInfo, (void**) &pNotificationInfo);
		}

		if (IFXSUCCESS(rc) && match && m_type != IFXNotificationType_Nil)
		{
			rc = pNotificationInfo->GetType(&type);
			if (IFXSUCCESS(rc)) {
				if (type != m_type)
					match = FALSE;
			}
		}

		if (IFXSUCCESS(rc) && match && m_id != IFXNotificationId_Nil)
		{
			rc = pNotificationInfo->GetId(&id);
			if (IFXSUCCESS(rc)) {
				if (id != m_id)
					match = FALSE;
			}
		}

		if (IFXSUCCESS(rc) && match && m_keyFilter)
		{
			rc = pNotificationInfo->GetKeyFilter(&keyFilter);
			if (IFXSUCCESS(rc)) {
				if (keyFilter != m_keyFilter)
					match = FALSE;
			}
		}
		if (IFXSUCCESS(rc) && match && m_bitFilter)
		{
			rc = pNotificationInfo->GetBitFilter(&bitFilter);
			if (IFXSUCCESS(rc)) {
				if ((bitFilter & m_bitFilter) != 0)
					match = FALSE;
			}
		}
		if (IFXSUCCESS(rc) && match && m_pObjectFilter != NULL)
		{
			rc = pNotificationInfo->GetObjectFilter(&pObjectFilter);
			if (IFXSUCCESS(rc)) {
				if (pObjectFilter != m_pObjectFilter)
					match = FALSE;
			}
		}
	}

	IFXRELEASE(pObjectFilter);
	IFXRELEASE(pNotificationInfo);

	if (IFXSUCCESS(rc))
	{
		if (match)
			*pResult = TRUE;
		else
			*pResult = FALSE;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetSortKey(U32 * pKey)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pKey)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pKey = m_id;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetTaskManager(IFXTaskManager * pTaskManager)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		IFXRELEASE(m_pTaskManager);
		m_pTaskManager = pTaskManager;
		if (m_pTaskManager)
			m_pTaskManager->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetTaskManager(IFXTaskManager ** ppTaskManager)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppTaskManager)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*ppTaskManager = m_pTaskManager;
		if (*ppTaskManager)
			(*ppTaskManager)->AddRef();
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetTaskHandle(IFXTaskHandle taskHandle)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_taskHandle = taskHandle;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetTaskHandle(IFXTaskHandle * pTaskHandle)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!pTaskHandle)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*pTaskHandle = m_taskHandle;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::SetUserData(void * pUserData)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc))
	{
		m_pUserData = pUserData;
	}

	return rc;
}

IFXRESULT CIFXNotificationInfo::GetUserData(void ** ppUserData)
{
	IFXRESULT rc = IFX_OK;

	if (!m_initialized)
		rc = IFX_E_NOT_INITIALIZED;
	else if (!ppUserData)
		rc = IFX_E_INVALID_POINTER;

	if (IFXSUCCESS(rc))
	{
		*ppUserData = m_pUserData;
	}

	return rc;
}
