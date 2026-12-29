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

#ifndef __IFXList_h__
#define __IFXList_h__

#include "IFXListContext.h"

#if IFXLIST_USEALLOCATOR==1
class IFXUnitAllocator;
#endif

class IFXCoreList
	{
	public:
					IFXCoreList(void);
virtual				~IFXCoreList(void);

		void		Clear(void);

		void		SetAutoDestruct(BOOL set)		{ m_autodestruct=set; }

		BOOL		GetAutoDestruct(void)			{ return m_autodestruct; }

		long		GetNumberElements(void) const	{ return m_length; }

		void		RemoveAll(void);

		BOOL		MoveNodeBefore(IFXListContext &from,IFXListContext &to)
					{	return CoreMoveNode(true,from,to); }

		BOOL		MoveNodeAfter(IFXListContext &from,IFXListContext &to)
					{	return CoreMoveNode(false,from,to); }

		BOOL		IsAtHead(IFXListContext &context) const
					{	return !context.GetCurrent() && !context.GetAtTail(); };

		BOOL		IsAtTail(IFXListContext &context) const
					{	return !context.GetCurrent() && context.GetAtTail(); };

#if IFXLIST_USEALLOCATOR==3

		void		Deallocate(void *ptr);
#else
static	void		Deallocate(void *ptr);
#endif

	protected:
		BOOL		CoreRemove(void *entry);
		BOOL		CoreRemove(void *entry, IFXListContext &context);
		void		*CoreSearchForElement(IFXListContext &context,
														void *entry) const;
		void		*CoreGetElement(long index) const;
		void		**CoreInsert(BOOL before,IFXListContext &context,
										void *entry,IFXListNode *existingNode);
		BOOL		CoreRemoveNode(IFXListNode *node);
		BOOL		CoreMoveNode(BOOL before,IFXListContext &from,
														IFXListContext &to);

		IFXListNode			*m_head;
		IFXListNode			*m_tail;
		long				m_length;
		BOOL				m_autodestruct;

#if IFXLIST_USEALLOCATOR==1
static	IFXUnitAllocator	*m_pAllocator;
#elif IFXLIST_USEALLOCATOR==2
static	IFXChunkPool		*m_pChunkPool;
#elif IFXLIST_USEALLOCATOR==3
		IFXUnitAllocator	m_allocator;
#endif

static	U32					m_listCount;

	private:
		void		*InternalToHead(IFXListContext &context) const;
		void		*InternalGetCurrent(IFXListContext &context) const;
		void		*InternalPostIncrement(IFXListContext &context) const;
		void		InternalDetachNode(IFXListNode *node);
	};

template <class T> class IFXList: public IFXCoreList
	{
	public:
				IFXList(void)												{ }
virtual			~IFXList(void)
				{
					if(m_autodestruct)
						DeleteAll();
					else
						RemoveAll();
				}

		T		**InsertBefore(IFXListContext &context,T *entry)
				{	return (T **)CoreInsert(true,context,(void *)entry,NULL); }

		T		**InsertAfter(IFXListContext &context,T *entry)
				{	return (T **)CoreInsert(false,context,(void *)entry,NULL); }

		T		**Prepend(T *entry)
				{
					IFXListContext context;
					context.SetCurrent(m_head);

#if IFXLIST_CHECKPOINTER
					context.SetCorePointer(this);
#endif
					return (T **)CoreInsert(false,context,(void *)entry,NULL);
				}

		T		**Append(T *entry)
				{
					IFXListContext context;
					context.SetCurrent(m_tail);
#if IFXLIST_CHECKPOINTER
					context.SetCorePointer(this);
#endif
					return (T **)CoreInsert(false,context,(void *)entry,NULL);
				}

		void	Append(IFXList<T> &list)
				{
					T *pT;
					IFXListContext context;
					list.ToHead(context);
					while((pT=list.PostIncrement(context))!=NULL)
						Append(pT);
				}

		BOOL	Remove(T *entry)
				{	return CoreRemove((void *)entry); }

		BOOL	Remove(T *entry, IFXListContext &hint)
				{	return CoreRemove((void *)entry, hint); }

		void	DeleteAll(void)
				{
					while( m_head != NULL)
					{

						T *ptr=(T *)m_head->GetPointer();
#ifdef _DEBUG
						BOOL result =
#endif
						CoreRemoveNode(m_head);
						IFXASSERT(result);
						delete ptr;
					}
				}

		BOOL	DeleteCurrent(IFXListContext &context)
				{
					IFXListNode *node=context.GetCurrent();

					if(node)
					{
						T *ptr=(T *)node->GetPointer();
						BOOL success=CoreRemoveNode(node);
						IFXASSERT(success);
						delete ptr;
						return success;
					}

					return false;
				};

		BOOL	Delete(T *entry)
				{
					BOOL result=Remove(entry);
					delete entry;

					return result;
				};

		T		*ToHead(IFXListContext &context) const
				{
					context.SetCurrent(m_head);
#if IFXLIST_CHECKPOINTER
					context.SetCorePointer(this);
#endif
					return GetCurrent(context);
				}

		T		*ToTail(IFXListContext &context) const
				{
					context.SetCurrent(m_tail);
#if IFXLIST_CHECKPOINTER
					context.SetCorePointer(this);
#endif
					return GetCurrent(context);
				}

		T		*SearchForElement(IFXListContext &context,T *entry) const
				{
					return (T *)
						(CoreSearchForElement(context,(void *)entry));
				}

		T		*SearchForContent(IFXListContext &context,const T *value) const
				{
					if(!value)
						return NULL;

					ToHead(context);

					T *entry2;
					while( (entry2=GetCurrent(context)) != NULL)
					{
						if(*entry2==*value)
							break;
						else
							PostIncrement(context);
					}

					if(!entry2)
						return NULL;

					return GetCurrent(context);
				}

		T		*PostIncrement(IFXListContext &context) const
				{

					IFXListNode *node,*next;

					if((node=context.GetCurrent())!=NULL)
					{
						context.SetCurrent(next=node->GetNext());
						if(!next)
							context.SetAtTail(true);
						return (T *)(node->GetPointer());
					}
					else if(!IsAtTail(context))
						context.SetCurrent(m_head);

					return (T *)NULL;
				}

		T		*PostDecrement(IFXListContext &context) const
				{

					IFXListNode *node=context.GetCurrent();

					if(node)
					{
						context.SetCurrent(node->GetPrevious());
						context.SetAtTail(false);
						return (T *)(node->GetPointer());
					}
					else if(IsAtTail(context))
						context.SetCurrent(m_tail);

					context.SetAtTail(false);
					return (T *)NULL;
				}

		T		*GetHead(void) const
				{
					return m_head? (T *)(m_head->GetPointer()): (T *)NULL;
				}

		T		*GetTail(void) const
				{
					return m_tail? (T *)(m_tail->GetPointer()): (T *)NULL;
				}

		T		*GetCurrent(IFXListContext &context) const
				{
#if IFXLIST_CHECKPOINTER
					context.CheckCorePointer(this);
#endif
					IFXListNode *node=context.GetCurrent();
					return node? (T *)(node->GetPointer()): (T *)NULL;
				}

		T		*PreIncrement(IFXListContext &context) const
				{
					PostIncrement(context);
					return GetCurrent(context);
				}

		T		*PreDecrement(IFXListContext &context) const
				{
					PostDecrement(context);
					return GetCurrent(context);
				}

		T		*GetElement(long index) const
				{	return (T *)CoreGetElement(index); }
	};

#endif
