//***************************************************************************
//
//  Copyright (c) 2000 - 2006 Intel Corporation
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

#ifndef __IFXException_h__
#define __IFXException_h__

#include <stdarg.h>

#include "IFXDebug.h"
#include "IFXString.h"

class IFXException
{
	public:

		IFXException( void )
		{
#ifdef IFX_E_ASSERT
			IFXASSERT( FALSE );
#endif
		}

		IFXException( const IFXRESULT result )
		{
			m_result = result;
#ifdef IFX_E_ASSERT
			IFXASSERT( FALSE );
#endif
		}

		IFXException( const IFXCHAR* pText )
		{
			m_result = IFX_E_UNDEFINED;
			m_text = pText;
#ifdef IFX_E_ASSERT
			IFXASSERT( FALSE );
#endif
		}

		IFXException( const IFXCHAR* pFmt, ... )
		{
			m_result = IFX_E_UNDEFINED;
			va_list ap;
			va_start( ap, pFmt );

			m_text.VSPrintf( pFmt, ap );

			va_end( ap );
#ifdef IFX_E_ASSERT
			IFXASSERT( FALSE );
#endif
		}

		IFXException( const IFXRESULT result, const IFXCHAR* pFmt, ... )
		{
			m_result = result;
			va_list ap;
			va_start( ap, pFmt );

			m_text.VSPrintf( pFmt, ap );

			va_end( ap );
#ifdef IFX_E_ASSERT
			IFXTRACE_GENERIC( L"ASSERTION: %ls\n", m_text.Raw() );
			IFXASSERT( FALSE );
#endif
		}

		IFXException( const IFXException& rOther )
		{
			*this = rOther;
#ifdef IFX_E_ASSERT
			IFXASSERT( FALSE );
#endif
		}

		virtual	~IFXException( void )
		{
		}

		IFXException& operator=( const IFXException& rOther )
		{
			if ( this != &rOther )
			{
				m_result = rOther.m_result;
				m_text = rOther.m_text;
			}

			return *this;
		}

		IFXRESULT GetIFXResult( void )
		{
			return m_result;
		}

		const IFXString& GetText( void )
		{
			return m_text;
		}

		void Log( void )
		{
			IFXTRACE_GENERIC(
				L"EXCEPTION: 0x%08lX %ls\n",
				m_result,
				( NULL != m_text.Raw() ) ? m_text.Raw() : L"" );
		}

	protected:
		IFXRESULT	m_result;
		IFXString	m_text;
};

#endif
