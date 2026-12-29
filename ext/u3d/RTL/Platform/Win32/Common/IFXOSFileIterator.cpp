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
//  IFXOSFileIterator.cpp
//
//  This file describes the class which allows to specify path and
//  mask for files and iterate through them.
//
//  WIN32 version
//
//***************************************************************************

#include "IFXOSFileIterator.h"
#include <windows.h>

#define IFXOSFI_SUBDIR  L"plugins"
#define IFXOSFI_EXT     L"*.dll"
#define IFXOSFI_EXTALL  L"*"
#define IFXOSFI_CURRDIR L"."
#define IFXOSFI_UPPRDIR L".."

IFXOSFileIterator::IFXOSFileIterator()
{
	IFXRESULT res;
	res = this->OpenIterator( IFXOSFI_SUBDIR );

	m_filesExtension.Assign( IFXOSFI_EXT );

	if( IFXSUCCESS( res ) )
	{
		m_isOk = TRUE;
	}
	else
	{
		m_isOk = FALSE;
	}
}

IFXOSFileIterator::IFXOSFileIterator( const IFXCHAR *filesPath, const IFXCHAR *filesExtension )
{
	IFXRESULT res;

	if( NULL != filesPath )
	{
		res = this->OpenIterator( filesPath );
	}
	else
	{
		res = this->OpenIterator( IFXOSFI_SUBDIR );
	}

	if( NULL != filesExtension )
	{
		if( filesExtension[0] != '*' && filesExtension[1] != '.' )
		{
			m_filesExtension.Assign( L"*." );
			m_filesExtension.Concatenate( filesExtension );
		}
		else
		{
			m_filesExtension.Assign( filesExtension );
		}
	}
	else
	{
		m_filesExtension.Assign( IFXOSFI_EXT );
	}

	if( IFXSUCCESS( res ) )
	{
		m_isOk = TRUE;
	}
	else
	{
		m_isOk = FALSE;
	}
}

BOOL IFXOSFileIterator::IsOk(void) const
{
	return m_isOk;
}

IFXOSFileIterator::~IFXOSFileIterator()
{
	this->CloseIterator();
}

IFXRESULT IFXOSFileIterator::OpenIterator( const IFXCHAR *filesPath )
{
	IFXRESULT res = IFX_OK;
	m_depth = 0;
	m_count = 0;
	m_plugins.Clear();

	IFXCHAR pluginLocation[ IFXOSFI_MAXPATHLEN ];

	HMODULE mod = GetModuleHandle(L"IFXCore.dll");
	if( !mod )
	{
		res = IFX_E_NOT_DONE;
	}
	else
	{
		if( !GetModuleFileName( mod, (LPTSTR)pluginLocation, IFXOSFI_MAXPATHLEN ) )
		{
			res = IFX_E_NOT_DONE;
		}
	}

	if( IFXSUCCESS( res ) )
	{

		*wcsrchr(pluginLocation, '\\') = 0;
		wcscat(pluginLocation, L"\\");
		wcscat(pluginLocation, filesPath);
		wcscat(pluginLocation, L"\\");

		m_pluginLocation.Assign( pluginLocation );
	}

	return res;
}

void IFXOSFileIterator::CloseIterator()
{

}

IFXRESULT IFXOSFileIterator::GetPlugins(  IFXString& rPlugins, U32& rPluginCount )
{
	IFXString empty(L"");

	IFXRESULT res = GetPlugins( &empty );

	if( IFXSUCCESS( res ) )
	{

		rPlugins.Assign( &m_plugins );

		rPluginCount = m_count;
	}
	else
	{

		m_plugins.Clear();
	}

	return res;
}

void IFXOSFileIterator::GetPluginsLocation( IFXString& rLocation )
{
	rLocation.Assign( &m_pluginLocation );
}

IFXRESULT IFXOSFileIterator::GetPlugins( IFXString *subPath )
{
	IFXRESULT result = IFX_OK;
	WIN32_FIND_DATA data;
	BOOL res = FALSE;
	HANDLE hdl;
	IFXString tempPath;

	ProcessDir( subPath );

	IFXString localPath( m_pluginLocation );
	localPath.Concatenate( subPath );
	localPath.Concatenate( IFXOSFI_EXTALL );

	hdl = FindFirstFile( localPath.Raw(), &data );

	if( INVALID_HANDLE_VALUE != hdl )
	{

		do
		{

			tempPath.Assign( &m_pluginLocation );
			tempPath.Concatenate( subPath );
			tempPath.Concatenate( data.cFileName );

			if( IsDir( &tempPath ) > 0 && m_depth < IFXOSFI_MAXDEPTH &&
				wcscmp( data.cFileName, IFXOSFI_CURRDIR ) && wcscmp( data.cFileName, IFXOSFI_UPPRDIR ) )
			{

				tempPath.Assign( subPath );
				tempPath.Concatenate( data.cFileName );
				tempPath.Concatenate( L"\\" );

				m_depth++;

				GetPlugins( &tempPath );

				m_depth--;
			}

			res = FindNextFile( hdl, &data );

		} while( res );

		FindClose( hdl );
	}

	return result;
}

IFXRESULT IFXOSFileIterator::ProcessDir( IFXString *subPath )
{
	HANDLE hdl;
	BOOL isDone = FALSE;
	WIN32_FIND_DATA data;
	IFXRESULT res = IFX_OK;
	IFXString tempPath;

	IFXString localPath( m_pluginLocation );
	localPath.Concatenate( subPath );
	localPath.Concatenate( m_filesExtension );

	hdl = FindFirstFile( localPath.Raw(), &data );

	if( INVALID_HANDLE_VALUE == hdl )
	{
		isDone = TRUE;
	}

	if( !isDone )
	{

		do
		{

			tempPath.Assign( &m_pluginLocation );
			tempPath.Concatenate( subPath );
			tempPath.Concatenate( data.cFileName );

			if( !IsDir( &tempPath ) )
			{
				m_plugins.Concatenate( subPath );
				m_plugins.Concatenate( data.cFileName );
				m_plugins.Concatenate( IFXOSFI_DELIM );

				m_count++;
			}

		} while( FindNextFile( hdl, &data ) );

		FindClose( hdl );
	}

	return res;
}

int IFXOSFileIterator::IsDir( IFXString *name )
{
	int res = 0;
	BOOL res1;
	WIN32_FILE_ATTRIBUTE_DATA attr;

	res1 = GetFileAttributesEx( name->Raw(), GetFileExInfoStandard, (LPVOID)&attr );

	if( ( FILE_ATTRIBUTE_DIRECTORY & attr.dwFileAttributes ) && res1 )
	{
		res = 1;
	}

	if( !res1 )
	{
		res = -1;
	}

	return res;
}
