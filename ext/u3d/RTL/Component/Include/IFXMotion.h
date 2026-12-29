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

#ifndef IFXMOTION_H
#define IFXMOTION_H

#include "IFXKeyTrackArray.h"

class IFXInstant;

class IFXMotion
{
public:
	IFXMotion(void)
	{
							SetName(L"");
		Reset();
	}

	virtual	~IFXMotion(void)
	{
		Reset();
	}

	void Reset(void)
	{
		m_tracks.Clear();
	}

	IFXString& GetName(void)	{ return m_name; }

	const IFXString& GetNameConst(void) const { return m_name; }

	void SetName( const IFXString& name)	{ m_name.Assign(&name); }

	void CalcInstantConst(F32 time,U32 track,
							IFXInstant *instant,
							IFXListContext *context=NULL) const
	{
		GetTrackConst(track).CalcInstantConst(time,instant,context);
	}

	I32 GetTrackIndexByName(const IFXString& name);

	U32 GetNumberTracks(void)
	{
		return m_tracks.GetNumberElements();
	}

	IFXKeyTrack& GetTrack(U32 index)
	{
		IFXASSERT(index<m_tracks.GetNumberElements());
		return m_tracks[index];
	}

	const IFXKeyTrack& GetTrackConst(U32 index) const
	{
		IFXASSERT(index<m_tracks.GetNumberElements());
		return m_tracks[index];
	}

	IFXRESULT GetTimeLimits(F32 *min,F32 *max);

	U32 CreateTrack(const IFXString &name)
	{
		IFXKeyTrack &track=m_tracks.CreateNewElement();
		track.SetName(name);

		return m_tracks.GetNumberElements()-1;
	}

	IFXKeyTrackArray& GetTracks(void)		{ return m_tracks; }

	void FilterAllTracks(F32 deltatime)
	{
		U32 m,numtracks=m_tracks.GetNumberElements();
		for(m=0;m<numtracks;m++)
			m_tracks[m].Filter(deltatime);
	}

	void CompressAllTracks(F32 deltaposition,
							F32 deltarotation,F32 deltascale=0.01f)
	{
		U32 m,numtracks=m_tracks.GetNumberElements();
		for(m=0;m<numtracks;m++)
			m_tracks[m].Compress(deltaposition,
								deltarotation,deltascale);
	}

private:
	IFXKeyTrackArray m_tracks;
	IFXString		 m_name;
};

#endif
