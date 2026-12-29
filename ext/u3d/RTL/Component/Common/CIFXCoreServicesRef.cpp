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
//	CIFXCoreServicesRef.cpp
//
//	DESCRIPTION:
//		Implementation of the CIFXCoreServicesRef class which implements the
//		IFXCoreServicesRef interface. Objects of this class are used to
//		prevent circular reference problems that might exist when multiple
//		references to the CoreServices object are created.
//
//	NOTES
//      End users should not directly create and use this CoreServices
//		reference object even though it's interface is exposed. The
//		CIFXCoreServices objects will create this reference object as a sub-
//		object. When other components are created by the CIFXCoreServices
//		component they will be Initialized with a reference to this Reference
//		object.
//
//*****************************************************************************

#include "CIFXCoreServicesRef.h"

#include "IFXCheckX.h"
#include "IFXCoreCIDs.h"

IFXRESULT
IFXAPI_CALLTYPE CIFXCoreServicesRef_Factory( IFXREFIID interfaceId, void** ppInterface )
{
	IFXRESULT	result = IFX_E_UNDEFINED;

	if ( ppInterface )
	{

		CIFXCoreServicesRef	*pComponent	= new CIFXCoreServicesRef;

		if ( pComponent )
		{

			pComponent->AddRef();

			result = pComponent->QueryInterface( interfaceId, ppInterface );

			pComponent->Release();
		}
		else
		{
			result = IFX_E_OUT_OF_MEMORY;
		}
	}
	else
	{
		result = IFX_E_INVALID_POINTER;
	}

	return result;
}

IFXRESULT
CIFXCoreServicesRef::SetReference( IFXCoreServices* pCoreServices )
{

	m_pCoreServices = pCoreServices;

	IFXRETURN( IFX_OK );
}

IFXRESULT
CIFXCoreServicesRef::Initialize( U32 uProfile, F64 units )
{
	IFXRETURN( IFX_E_UNDEFINED );
}

IFXRESULT
CIFXCoreServicesRef::GetScheduler( IFXREFIID interfaceId, void** ppv )
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetScheduler( interfaceId, ppv );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetNotificationManager( IFXREFIID interfaceId, void** ppv )
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetNotificationManager( interfaceId, ppv );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetSceneGraph( IFXREFIID interfaceId, void** ppv )
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetSceneGraph( interfaceId, ppv );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetNameMap( IFXREFIID interfaceId, void** ppv )
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetNameMap( interfaceId, ppv );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetFileReferencePalette( IFXPalette** ppv )
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetFileReferencePalette( ppv );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::SetBaseURL(const IFXString& sURL)
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->SetBaseURL(sURL);
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetBaseURL(IFXString& sURL)
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetBaseURL(sURL);
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetProfile(U32& rProfile)
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetProfile(rProfile);
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetUnits(F64& rUnits)
{
	IFXRESULT result = IFX_OK;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetUnits(rUnits);
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

IFXRESULT
CIFXCoreServicesRef::GetWeakInterface( IFXCoreServices** ppCoreServices )
{
	IFXRESULT	result;

	if ( m_pCoreServices )
		result = m_pCoreServices->GetWeakInterface( ppCoreServices );
	else
		result = IFX_E_NOT_INITIALIZED;

	IFXRETURN( result );
}

U32 CIFXCoreServicesRef::AddRef()
{

	return ++m_uRefCount;
}

U32 CIFXCoreServicesRef::Release()
{

	if( 1 == m_uRefCount )
	{
		delete this;

		return 0;
	}

	return --m_uRefCount;
}

IFXRESULT
CIFXCoreServicesRef::QueryInterface( IFXREFIID	interfaceId, void** ppInterface )
{
	IFXRESULT	result	= IFX_OK;

	if ( ppInterface )
	{
		if ( interfaceId == IID_IFXCoreServicesRef ||
			 interfaceId == IID_IFXUnknown )
		{
			*ppInterface = static_cast<IFXCoreServicesRef*>(this);
		}
		else if ( interfaceId == IID_IFXCoreServices )
		{
			*ppInterface = static_cast<IFXCoreServices*>(this);
		}
		else if ( IID_IFXMetaDataX == interfaceId )
		{
			*ppInterface = static_cast<IFXMetaDataX*>(this);
		}
		else
		{
			*ppInterface = NULL;
			result = IFX_E_UNSUPPORTED;
		}
		if ( IFXSUCCESS( result ) )
			AddRef();
	}
	else
	{
		result = IFX_E_INVALID_POINTER;
	}

	return result;
}

CIFXCoreServicesRef::CIFXCoreServicesRef()
{
	m_uRefCount			= 0;
	m_pCoreServices		= NULL;
}

CIFXCoreServicesRef::~CIFXCoreServicesRef() {
}

void CIFXCoreServicesRef::GetCountX(U32& rCount)const
{
	((CIFXCoreServices*)m_pCoreServices)->GetCountX(rCount);
}

IFXRESULT CIFXCoreServicesRef::GetIndex(const IFXString& rKey, U32& uIndex)
{
	return ((CIFXCoreServices*)m_pCoreServices)->GetIndex(rKey, uIndex);
}

void CIFXCoreServicesRef::GetKeyX(U32 index, IFXString& rOutKey)
{
	((CIFXCoreServices*)m_pCoreServices)->GetKeyX(index, rOutKey);
}

void CIFXCoreServicesRef::GetAttributeX(U32 uIndex, IFXMetaDataAttribute& rValueType)
{
	((CIFXCoreServices*)m_pCoreServices)->GetAttributeX(uIndex, rValueType);
}

void CIFXCoreServicesRef::SetAttributeX(U32 uIndex, const IFXMetaDataAttribute& rValueType)
{
	((CIFXCoreServices*)m_pCoreServices)->SetAttributeX(uIndex, rValueType);
}

void CIFXCoreServicesRef::GetBinaryX(U32 uIndex, U8* pDataBuffer)
{
	((CIFXCoreServices*)m_pCoreServices)->GetBinaryX(uIndex, pDataBuffer);
}

void CIFXCoreServicesRef::GetBinarySizeX(U32 uIndex, U32& rSize)
{
	((CIFXCoreServices*)m_pCoreServices)->GetBinarySizeX(uIndex, rSize);
}

void CIFXCoreServicesRef::GetStringX(U32 uIndex, IFXString& rValue)
{
	((CIFXCoreServices*)m_pCoreServices)->GetStringX(uIndex, rValue);
}

void CIFXCoreServicesRef::GetPersistenceX(U32 uIndex, BOOL& rPersistence)
{
	((CIFXCoreServices*)m_pCoreServices)->GetPersistenceX(uIndex, rPersistence);
}

void CIFXCoreServicesRef::SetBinaryValueX(const IFXString& rKey, U32 length, const U8* data)
{
	((CIFXCoreServices*)m_pCoreServices)->SetBinaryValueX(rKey, length, data);
}

void CIFXCoreServicesRef::SetStringValueX(const IFXString& rKey, const IFXString& rValue)
{
	((CIFXCoreServices*)m_pCoreServices)->SetStringValueX(rKey, rValue);
}

void CIFXCoreServicesRef::SetPersistenceX(U32 uIndex, BOOL value)
{
	((CIFXCoreServices*)m_pCoreServices)->SetPersistenceX(uIndex, value);
}

void CIFXCoreServicesRef::DeleteX(U32 uIndex)
{
	((CIFXCoreServices*)m_pCoreServices)->DeleteX(uIndex);
}

void CIFXCoreServicesRef::DeleteAll()
{
	((CIFXCoreServices*)m_pCoreServices)->DeleteAll();
}

void CIFXCoreServicesRef::AppendX(IFXMetaDataX* pSource)
{
	((CIFXCoreServices*)m_pCoreServices)->AppendX(pSource);
}

void CIFXCoreServicesRef::GetEncodedKeyX(U32 uIndex, IFXString& rOutKey)
{
	((CIFXCoreServices*)m_pCoreServices)->GetEncodedKeyX(uIndex, rOutKey);
}

void CIFXCoreServicesRef::GetSubattributesCountX(U32 uIndex, U32& rCountSubattributes)
{
	((CIFXCoreServices*)m_pCoreServices)->GetSubattributesCountX(uIndex, rCountSubattributes);
}

IFXRESULT CIFXCoreServicesRef::GetSubattributeIndex(U32 uIndex, const IFXString& rSubattributeName, U32& rSubattributeIndex)
{
	return ((CIFXCoreServices*)m_pCoreServices)->GetSubattributeIndex(uIndex, rSubattributeName, rSubattributeIndex);
}

void CIFXCoreServicesRef::GetSubattributeNameX(U32 uIndex, U32 uSubattributeIndex, IFXString& rSubattributeName)
{
	((CIFXCoreServices*)m_pCoreServices)->GetSubattributeNameX(uIndex, uSubattributeIndex, rSubattributeName);
}

void CIFXCoreServicesRef::GetSubattributeValueX(U32 uIndex, U32 uSubattributeIndex, IFXString*& pSubattributeValue)
{
	((CIFXCoreServices*)m_pCoreServices)->GetSubattributeValueX(uIndex, uSubattributeIndex, pSubattributeValue);
}

void CIFXCoreServicesRef::SetSubattributeValueX(U32 uIndex, const IFXString& rSubattributeName, const IFXString* pSubattributeValue)
{
	((CIFXCoreServices*)m_pCoreServices)->SetSubattributeValueX(uIndex, rSubattributeName, pSubattributeValue);
}

void CIFXCoreServicesRef::DeleteSubattributeX(U32 uIndex, U32 uSubattributeIndex)
{
	((CIFXCoreServices*)m_pCoreServices)->DeleteSubattributeX(uIndex, uSubattributeIndex);
}

void CIFXCoreServicesRef::DeleteAllSubattributes(U32 uIndex)
{
	((CIFXCoreServices*)m_pCoreServices)->DeleteAllSubattributes(uIndex);
}
