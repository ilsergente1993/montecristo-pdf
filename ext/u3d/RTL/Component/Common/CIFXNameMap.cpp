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

#include "CIFXNameMap.h"
#include "IFXCoreServices.h"
#include "IFXCoreCIDs.h"
#include <time.h>
#include <stdlib.h>

IFXRESULT IFXAPI_CALLTYPE CIFXNameMap_Factory(IFXREFIID interfaceId, void** ppInterface)
{
	IFXRESULT result;

	if ( ppInterface )
	{

		CIFXNameMap *pComponent = new CIFXNameMap;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
			result = IFX_E_OUT_OF_MEMORY;
	}
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN( result );
}

U32 CIFXNameMap::AddRef( )
{
	return ++m_uRefCount;
}

U32 CIFXNameMap::Release( )
{
	if ( !( --m_uRefCount ) )
	{
		delete this;

		return 0;
	}

	return m_uRefCount;
}

IFXRESULT
CIFXNameMap::QueryInterface( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if (interfaceId == IID_IFXNameMap)
		{
			*ppInterface = ( IFXNameMap* ) this;
			this->AddRef();
		}
		else if (interfaceId == IID_IFXUnknown)
		{
			*ppInterface = ( IFXUnknown* ) this;
			this->AddRef();
		}
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}
	}
	else
		result = IFX_E_INVALID_POINTER;

	IFXRETURN( result );
}

CIFXNameMap::CIFXNameMap( ) : m_uRefCount( 0 )
{
	m_bInitialized = FALSE;
}

CIFXNameMap::~CIFXNameMap( )
{
}

IFXRESULT CIFXNameMap::Initialize(U32 uPalettesNum)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized) {
		m_aNameHash.ResizeToAtLeast(uPalettesNum);
		m_aNameMapHash.ResizeToAtLeast(uPalettesNum);
		m_bInitialized = TRUE;
		m_uLastLoadId = 1;
	} else {
		m_aNameHash.Clear();
		m_aNameMapHash.Clear();
		m_aNameHash.ResizeToAtLeast(uPalettesNum);
		m_aNameMapHash.ResizeToAtLeast(uPalettesNum);
	}

	return rc;
}

IFXRESULT CIFXNameMap::GenerateScopeId(U32& uScopeId)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		uScopeId = m_uLastLoadId;
		m_uLastLoadId++;
	}

	return rc;
}

IFXRESULT CIFXNameMap::NewScope(U32 uScopeId, IFXCollisionPolicy uPolicy)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (m_aScope.Has(uScopeId))
		rc = IFX_E_ALREADY_INITIALIZED;

	if ((uPolicy != IFXCOLLISIONPOLICY_DISCARD) &&
		(uPolicy != IFXCOLLISIONPOLICY_REPLACE) &&
		(uPolicy != IFXCOLLISIONPOLICY_PREPENDALL) &&
		(uPolicy != IFXCOLLISIONPOLICY_PREPENDCOLLIDED) &&
		(uPolicy != IFXCOLLISIONPOLICY_POSTMANGLE))
			rc = IFX_E_BAD_PARAM;

	if (IFXSUCCESS(rc)) {
		m_aScope[uScopeId].uCollisionPolicy = uPolicy;
		m_aScope[uScopeId].sPrefix = "copy_";
		m_aScope[uScopeId].sWorldAlias = PALETTE_DEFAULT_GROUP;
		m_aScope[uScopeId].uProfile = 0;
		m_aScope[uScopeId].units = 1.0f;
	}

	return rc;
}

IFXRESULT CIFXNameMap::DeleteScope(U32 uScopeId)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		m_aScope.Remove(uScopeId);
	}

	return rc;
}

IFXRESULT CIFXNameMap::SetPrefix(U32 uScopeId, const IFXString& sPrefix)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		m_aScope[uScopeId].sPrefix = sPrefix;
	}

	return rc;
}

IFXRESULT CIFXNameMap::SetCollisionPolicy(U32 uScopeId, IFXCollisionPolicy uPolicy)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		if ((uPolicy == IFXCOLLISIONPOLICY_DISCARD) ||
			(uPolicy == IFXCOLLISIONPOLICY_REPLACE) ||
			(uPolicy == IFXCOLLISIONPOLICY_PREPENDALL) ||
			(uPolicy == IFXCOLLISIONPOLICY_PREPENDCOLLIDED) ||
			(uPolicy == IFXCOLLISIONPOLICY_POSTMANGLE))
			m_aScope[uScopeId].uCollisionPolicy = uPolicy;
		else
			rc = IFX_E_BAD_PARAM;
	}

	return rc;
}

IFXRESULT CIFXNameMap::GetWorldAlias(U32 uScopeId, IFXString& rsWorldAlias)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		rsWorldAlias = (m_aScope[uScopeId].sWorldAlias);
	}

	return rc;
}

IFXRESULT CIFXNameMap::SetWorldAlias(U32 uScopeId, const IFXString& sWorldAlias)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		m_aScope[uScopeId].sWorldAlias = sWorldAlias;
	}

	return rc;
}

IFXRESULT CIFXNameMap::GetProfile(U32 uScopeId, U32& rProfile)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		rProfile = (m_aScope[uScopeId].uProfile);
	}

	return rc;
}

IFXRESULT CIFXNameMap::SetProfile(U32 uScopeId, const U32 uProfile)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		m_aScope[uScopeId].uProfile = uProfile;
	}

	return rc;
}

IFXRESULT CIFXNameMap::GetUnits(U32 uScopeId, F64& rUnits)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		rUnits = (m_aScope[uScopeId].units);
	}

	return rc;
}

IFXRESULT CIFXNameMap::SetUnits(U32 uScopeId, const F64 units)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		m_aScope[uScopeId].units = units;
	}

	return rc;
}

IFXRESULT CIFXNameMap::Reserve(U32 uPaletteId, const IFXString& sName)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized)
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {

		if (m_aNameHash[uPaletteId].Has(sName))
			rc = IFX_E_KEY_ALREADY_EXISTS;

		if (IFXSUCCESS(rc)) {
			m_aNameHash[uPaletteId][sName] = 0;
		}
	}

	return rc;
}

BOOL CIFXNameMap::IsExist(U32 uScopeId, U32 uPaletteId, const IFXString& sName)
{
	IFXRESULT rc = TRUE;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = FALSE;

	if (TRUE == rc) {
		IFXString sEntryName = Scope(uScopeId, sName);
		if (!m_aNameMapHash[uPaletteId].Has(sEntryName))
			rc = FALSE;
	}

	return rc;
}

IFXRESULT CIFXNameMap::AddCustom(U32 uScopeId, U32 uPaletteId, const IFXString& sOldName, const IFXString& sNewName)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {

		if (IsExist(uScopeId, uPaletteId, sOldName) || m_aNameHash[uPaletteId].Has(sNewName))
			rc = IFX_E_KEY_ALREADY_EXISTS;
		if (IFXSUCCESS(rc)) {

			IFXNameMapEntry nme;
			nme.uScopeId = uScopeId;
			nme.sOldName = sOldName;
			nme.sNewName = sNewName;
			IFXString sEntryName = Scope(uScopeId, sOldName);

			m_aNameMapHash[uPaletteId][sEntryName] = nme;

			if (!m_aNameHash[uPaletteId].Has(sOldName))
				m_aNameHash[uPaletteId][sOldName] = 0;

			if (sOldName != sNewName)
				m_aNameHash[uPaletteId][sNewName] = 0;
		}
	}

	return rc;
}

IFXRESULT CIFXNameMap::Map(U32 uScopeId, U32 uPaletteId, IFXString& rsName)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc) && !rsName.IsEmpty())
	{

		if (m_aNameHash[uPaletteId].Has(rsName) || (IFXCOLLISIONPOLICY_PREPENDALL == m_aScope[uScopeId].uCollisionPolicy))
		{
			IFXNameMapEntry* nme = NULL;
			IFXString sEntryName = Scope(uScopeId, rsName);

			if (TRUE == m_aNameMapHash[uPaletteId].Find(sEntryName, nme))
			{
				rsName = nme->sNewName;
			}
			else
			{

				switch (m_aScope[uScopeId].uCollisionPolicy)
				{
					case IFXCOLLISIONPOLICY_PREPENDALL:
					case IFXCOLLISIONPOLICY_PREPENDCOLLIDED:
					{

						sEntryName = m_aScope[uScopeId].sPrefix + rsName;

						AddCustom(uScopeId, uPaletteId, rsName, sEntryName);
						rsName = sEntryName;

						break;
					}
					case IFXCOLLISIONPOLICY_DISCARD:
					case IFXCOLLISIONPOLICY_REPLACE:
						break;
					case IFXCOLLISIONPOLICY_POSTMANGLE:
					{
						U32 uInstance = m_aNameHash[uPaletteId][rsName];

						do
						{
							uInstance++;
							sEntryName.ToString(uInstance, 10);
							sEntryName = rsName + sEntryName;
						} while (m_aNameHash[uPaletteId].Has(sEntryName));

						m_aNameHash[uPaletteId][rsName] = uInstance;

						AddCustom(uScopeId, uPaletteId, rsName, sEntryName);
						rsName = sEntryName;

						break;
					}
					default:
						rc = IFX_E_BAD_PARAM;
				}
			}
		}
		else
		{

			AddCustom(uScopeId, uPaletteId, rsName, rsName);
		}
	}

	return rc;
}

IFXRESULT CIFXNameMap::Unmap(U32 uScopeId, U32 uPaletteId, const IFXString& sName)
{
	IFXRESULT rc = IFX_OK;

	if (!m_bInitialized || !m_aScope.Has(uScopeId))
		rc = IFX_E_NOT_INITIALIZED;

	if (IFXSUCCESS(rc)) {
		IFXString sEntryName = Scope(uScopeId, sName);

		m_aNameMapHash[uPaletteId].Remove(sEntryName);

		m_aScope.GetFirst();
		BOOL bExist = FALSE;
		do {
			sEntryName = Scope(m_aScope.GetKey(), sName);
			if (m_aNameMapHash[uPaletteId].Has(sEntryName)) {
				bExist = TRUE;
				break;
			}
		} while (m_aScope.GetNext());

		if (!bExist)
			m_aNameHash[uPaletteId].Remove(sName);
	}

	return rc;
}

IFXString CIFXNameMap::Scope(U32 uScopeId, const IFXString& sName)
{
	IFXString sEntryName;
	sEntryName.ToString(uScopeId, 10);
	return sEntryName + "_" + sName;
}
