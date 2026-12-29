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

#ifndef __IFXListContext_h__
#define __IFXListContext_h__

#include "IFXDebug.h"
#include "IFXListNode.h"

#define	IFXLIST_STORE_CHECKPOINTER	TRUE

#define IFXLIST_CHECKPOINTER	(defined(_DEBUG) && IFXLIST_STORE_CHECKPOINTER)

class IFXListContext
{
	public:
						IFXListContext(void)				{ Init(); }

						IFXListContext(IFXListContext &operand)
						{
							Init();
							SetCurrent(operand.GetCurrent());
							SetAtTail(operand.GetAtTail());
						}

virtual					~IFXListContext(void)
						{
							if(m_current)
								m_current->DecReferences();
						}

		IFXListContext	&operator=(IFXListContext &operand)
						{
							SetCurrent(operand.GetCurrent());
							SetAtTail(operand.GetAtTail());
							return *this;
						}

		void			Init(void)
						{
							m_current=NULL;
							m_at_tail=false;
#if IFXLIST_CHECKPOINTER
							m_pCoreList=NULL;
#endif
						}

		IFXListNode		*GetCurrent(void)
						{
							CheckValid();
							return m_current;
						}

		void			SetCurrent(IFXListNode *set)
						{
							if(m_current)
								m_current->DecReferences();
							if(set)
							{
								IFXASSERT(set->GetValid());
								set->IncReferences();
							}
							m_current=set;
						}

		void			SetAtTail(bool set)					{ m_at_tail=set; };

		bool			GetAtTail(void)
						{
							return m_at_tail;
						}

	private:
		void			CheckValid(void)
						{

							if(!m_current || m_current->GetValid())
								return;

							IFXListNode *heir=m_current;
							while(heir && !heir->GetValid())
								heir=heir->GetHeir();

							if(heir && heir->GetValid())
							{

								SetCurrent(heir);
								SetAtTail(false);
							}

							else
							{
								SetCurrent(NULL);
								SetAtTail(false);
							}
						}

		IFXListNode		*m_current;
		bool			m_at_tail;

#if	IFXLIST_CHECKPOINTER
	public:

		void			SetCorePointer(const IFXCoreList *pSet)
													{ m_pCoreList=pSet; };

		bool			CheckCorePointer(const IFXCoreList *pCheck) const
							{
							if(m_pCoreList && m_pCoreList!=pCheck)
								IFXTRACE_GENERIC(L"IFXListContext::CheckCorePointer (%p) does not match %p\n",
								pCheck,m_pCoreList);
							IFXASSERT(!m_pCoreList || m_pCoreList==pCheck);
							return (!m_pCoreList || m_pCoreList==pCheck);
							};
	private:
		const IFXCoreList	*m_pCoreList;
#endif
};

#endif
