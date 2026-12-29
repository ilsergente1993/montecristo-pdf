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

#ifndef IFXKEYTRACK_H
#define IFXKEYTRACK_H

#include "IFXList.h"
#include "IFXKeyFrame.h"
#include "IFXVoidStar.h"

class IFXKeyTrack : public IFXList<IFXKeyFrame>
	{
	public:
						IFXKeyTrack(void)
						{
							SetName("Track");
							ToHead(m_current);
							SetAutoDestruct(true);
						}

		IFXKeyTrack		&operator=(const IFXKeyTrack &other)
						{
							IFXList<IFXKeyFrame>::operator=(other);
							return *this;
						}

virtual	void		 IFXAPI 	AllocElement(IFXVariant *get)
						{
							IFXKeyFrame *entry=new IFXKeyFrame();
							Append(entry);
							*get=entry;
						}

		void			CalcInstantConst(float time,IFXInstant *instant,
									IFXListContext *context=NULL) const;

		void			InsertNewKeyFrame(float time,const IFXInstant &instant,
											IFXListContext *context=NULL);

		IFXString		GetName(void)				{ return m_name; };

const	IFXString		&GetNameConst(void) const	{ return m_name; };

		void			SetName(IFXString set)		{ m_name=set; };

		void			Filter(F32 deltatime);

		void			Compress(F32 deltaposition,F32 deltarotation,
														F32	deltascale=0.01f);

	private:

		void			Sync(float time,IFXListContext *context) const;

		IFXString		m_name;
		IFXListContext	m_current;
	};

#endif
