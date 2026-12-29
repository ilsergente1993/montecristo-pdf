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

#ifndef IFXUpdatesGroup_h
#define IFXUpdatesGroup_h

#include "IFXUpdates.h"
#include "IFXDebug.h"
#include <memory.h>

class IFXUpdatesGroup
{
public:
	U32 AddRef();
	U32 Release();

	U32 GetNumUpdates()
	{
		return m_size;
	};

	IFXUpdates* GetUpdates(U32 index) { return m_updates[index]; };

	IFXUpdates* SetUpdates(U32 index, IFXUpdates* pUpdates);

	U32* GetSyncTable(U32 index) { return m_synchTables[index]; };

	U32* SetSyncTable(U32 index, U32* pTable);

	IFXRESULT Allocate(U32 numUpdates)
	{
		IFXRESULT returnCode = IFX_OK;
		IFXASSERT(m_updates == NULL  &&  m_synchTables == NULL);

		if (m_updates)
		{
			delete [] m_updates;
			m_updates = NULL;
		}

		if (m_synchTables)
		{
			delete [] m_synchTables;
			m_synchTables = NULL;
		}

		m_updates	  = new IFXUpdates*[numUpdates];
		m_synchTables = new U32*[numUpdates];

		if(m_updates && m_synchTables)
		{
			memset(m_updates,0,numUpdates*sizeof(IFXUpdates*));
			memset(m_synchTables,0,numUpdates*sizeof(U32*));
			m_size = numUpdates;
		}
		else
		{
			if (m_updates)
			{
				delete [] m_updates;
				m_updates = NULL;
			}

			if (m_synchTables)
			{
				delete [] m_synchTables;
				m_synchTables = NULL;
			}
			returnCode = IFX_E_OUT_OF_MEMORY;
		}
		return returnCode;
	};

	IFXUpdatesGroup()
	{
		m_RefCnt				= 1;
		m_size					= 0;
		m_updates				= NULL;
		m_synchTables 			= NULL;
		m_maxResolution 		= 0;
		m_finalMaxResolution	= 0;
	};

	~IFXUpdatesGroup()
	{
		IFXASSERT(m_RefCnt == 0);
		if(m_updates)
		{
			U32 i;
			for(i=0; i < m_size; i++) {
				if(m_updates[i])
				{
					delete m_updates[i];
					m_updates[i] = NULL;
				}
			}
			delete [] m_updates;
			m_updates = NULL;
		}

		if(m_synchTables)
		{
			U32 i;
			for(i=0; i<m_size; i++) {
				if(m_synchTables[i])
				{
					delete m_synchTables[i];
					m_synchTables[i] = NULL;
				}
			}
			delete [] m_synchTables;
			m_synchTables = NULL;
		}

		m_size					= 0;
		m_maxResolution 		= 0;
		m_finalMaxResolution	= 0;

	};

	U32 	GetMaxResolution		();

	U32 	GetFinalMaxResolution	();

	void	SetMaxResolution		(U32 max);

	void	SetFinalMaxResolution	(U32 max);

private:
	U32 m_RefCnt;

	U32				m_size;
	IFXUpdates		**m_updates;
	U32				**m_synchTables;

	U32 m_maxResolution;

	U32 m_finalMaxResolution;

};

IFXINLINE U32 IFXUpdatesGroup::AddRef()
{
	return ++m_RefCnt;
}

IFXINLINE U32 IFXUpdatesGroup::Release()
{
	if(m_RefCnt == 1)
	{
		m_RefCnt = 0;
		delete this;
		return 0;
	}
	return --m_RefCnt;
}

IFXINLINE U32 IFXUpdatesGroup::GetMaxResolution()
{
	return m_maxResolution;
}

IFXINLINE U32 IFXUpdatesGroup::GetFinalMaxResolution()
{
	return m_finalMaxResolution;
}

IFXINLINE void IFXUpdatesGroup::SetMaxResolution(U32 max)
{
	m_maxResolution = max;
}

IFXINLINE void IFXUpdatesGroup::SetFinalMaxResolution(U32 max)
{
	m_finalMaxResolution = max;
}

IFXINLINE IFXUpdates* IFXUpdatesGroup::SetUpdates(U32 index, IFXUpdates* pUpdates)
{

	if (m_updates[index] && (pUpdates != m_updates[index]))
	{
		delete m_updates[index];
		m_updates[index] = NULL;
	}

	return m_updates[index] = pUpdates;
}

IFXINLINE U32* IFXUpdatesGroup::SetSyncTable(U32 index, U32* pTable)
{
	if( m_synchTables[index] && (m_synchTables[index] != pTable) )
	{
		delete [] ( m_synchTables[index] );
		m_synchTables[index] = NULL;
	}
	return m_synchTables[index] = pTable;
}

#endif
