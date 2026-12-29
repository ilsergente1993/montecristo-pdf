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

#ifndef __IFXListNode_h__
#define __IFXListNode_h__

#include "IFXDataTypes.h"

class IFXCoreList;

#ifndef IFXLIST_USEALLOCATOR
#define	IFXLIST_USEALLOCATOR	1
#endif

class IFXListNode
	{
	public:

#if IFXLIST_USEALLOCATOR==3
						IFXListNode(void)	{ IFXASSERT(0); }
		void			Reset(IFXCoreList *corelist)
						{	m_pCoreList = corelist;
							Initialize(); }
#else
						IFXListNode(void)	{ Reset(); };

		void			Reset(void)			{ Initialize(); }
#endif

		void			SetPointer(void *set)			{ m_pointer=set; }

		void			*GetPointer(void) const			{ return m_pointer; }

		void			**GetPointerLocation(void)		{ return &m_pointer;}

		void			SetPrevious(IFXListNode *set)	{ m_previous=set; }

		IFXListNode		*GetPrevious(void) const		{ return m_previous;}

		void			SetNext(IFXListNode *set)		{ m_next=set; }

		IFXListNode		*GetNext(void) const			{ return m_next; }

		void			SetHeir(IFXListNode *set)		{ m_heir=set; }

		IFXListNode		*GetHeir(void) const			{ return m_heir; }

		void			SetValid(bool set)				{ m_valid=set;}

		bool			GetValid(void) const			{ return m_valid; }

		void			Abandon(void)
						{

							if(m_references>1)
							{
								if(m_next)
									m_heir=m_next;
								else
									m_heir=m_previous;

								if(m_heir)
									m_heir->IncReferences();
							}

							SetValid(false);
							DecReferences();
						}

		void			IncReferences(void)				{ m_references++; }

		void			DecReferences(void);

	private:
		void			Initialize(void)
						{
							m_references=1;
							m_valid=true;

							m_pointer=NULL;
							m_previous=NULL;
							m_next=NULL;
							m_heir=NULL;
						}

			long			m_references;
			bool			m_valid;
			void			*m_pointer;
#if IFXLIST_USEALLOCATOR==3
			IFXCoreList		*m_pCoreList;
#endif

			IFXListNode		*m_previous;
			IFXListNode		*m_next;
			IFXListNode		*m_heir;
};

#endif
