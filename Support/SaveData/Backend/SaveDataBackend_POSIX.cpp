//==============================================================================
//
//  SaveDataBackend_POSIX.cpp
//
//==============================================================================

//==============================================================================
//  INCLUDES
//==============================================================================

#include "SaveData/Backend/SaveDataBackend.hpp"

#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

//==============================================================================
//  LOCAL STORAGE
//==============================================================================

static xstring s_RootDirectory;

//==============================================================================
//  HELPER FUNCTIONS
//==============================================================================

static
xstring JoinPath( const xstring& Directory, const char* pName )
{
    xstring Path( Directory );
    if( !Path.IsEmpty() && ( Path.GetAt( Path.GetLength() - 1 ) != '/' ) )
    {
        Path += '/';
    }
    Path += pName;
    return Path;
}

//==============================================================================

static
xstring SaveDataRoot( void )
{
    return s_RootDirectory.IsEmpty() ? xstring( "SAVES" ) : JoinPath( s_RootDirectory, "SAVES" );
}

//==============================================================================

static
xstring SaveDataTempRoot( void )
{
    return JoinPath( SaveDataRoot(), ".tmp" );
}

//==============================================================================

static
xstring MakePath( const char* pName )
{
    return JoinPath( SaveDataRoot(), pName );
}

//==============================================================================

static
xstring MakeTempPath( const char* pName )
{
    xstring Path = JoinPath( SaveDataTempRoot(), pName );
    Path += ".tmp";
    return Path;
}

//==============================================================================

static
SaveDataStatus MapError( s32 Error )
{
    switch( Error )
    {
        case ENOENT:
        {
            return SaveDataStatus::NotFound;
        }
        break;

        case ENOSPC:
        {
            return SaveDataStatus::NoSpace;
        }
        break;

        case EACCES:
        case EPERM:
        case EROFS:
        {
            return SaveDataStatus::AccessDenied;
        }
        break;

        default:
        {
            return SaveDataStatus::IoError;
        }
        break;
    }
}

//==============================================================================
static
SaveDataStatus CheckAvailableSpace( s32 RequiredBytes )
{
    if( RequiredBytes <= 0 )
    {
        return SaveDataStatus::Success;
    }

    struct statvfs Info;
    if( ::statvfs( SaveDataRoot(), &Info ) != 0 )
    {
        return MapError( errno );
    }

    const u64 Available = static_cast<u64>( Info.f_bavail ) * Info.f_frsize;
    return Available < static_cast<u64>( RequiredBytes ) ? SaveDataStatus::NoSpace : SaveDataStatus::Success;
}

//==============================================================================

static
xbool HasTempSuffix( const char* pName )
{
    const s32 Length = pName ? x_strlen( pName ) : 0;
    return ( Length > 4 ) && ( x_strcmp( pName + Length - 4, ".tmp" ) == 0 );
}

//==============================================================================

static
xbool IsValidFileName( const char* pName )
{
    if( ( pName == NULL ) || ( pName[0] == '\0' ) || ( x_strcmp( pName, "." ) == 0 ) ||
        ( x_strcmp( pName, ".." ) == 0 ) || HasTempSuffix( pName ) )
    {
        return FALSE;
    }

    for( const char* pChar = pName; *pChar; ++pChar )
    {
        if( ( *pChar == '\\' ) || ( *pChar == '/' ) )
        {
            return FALSE;
        }
    }

    return TRUE;
}

//==============================================================================

static
SaveDataStatus EnsureDirectory( const char* pPath )
{
    const xstring Path( pPath );
    const s32 Length = Path.GetLength();
    for( s32 i = 1; i <= Length; ++i )
    {
        if( ( i != Length ) && ( pPath[i] != '/' ) )
        {
            continue;
        }
        if( ( i == 1 ) && ( pPath[0] == '/' ) )
        {
            continue;
        }

        const xstring Component = Path.Left( i );
        if( ::mkdir( Component, 0777 ) != 0 )
        {
            const s32 Error = errno;
            if( Error != EEXIST )
            {
                return MapError( Error );
            }

            struct stat Info;
            if( ::stat( Component, &Info ) != 0 )
            {
                return MapError( errno );
            }
            if( !S_ISDIR( Info.st_mode ) )
            {
                return SaveDataStatus::IoError;
            }
        }
    }
    return SaveDataStatus::Success;
}

//==============================================================================

static
xbool SyncDirectory( const xstring& Path )
{
    const s32 FileDescriptor = ::open( Path, O_RDONLY | O_DIRECTORY | O_CLOEXEC );
    if( FileDescriptor < 0 )
    {
        return FALSE;
    }

    const s32 SyncResult  = ::fsync( FileDescriptor );
    const s32 CloseResult = ::close( FileDescriptor );
    return ( SyncResult == 0 ) && ( CloseResult == 0 );
}

//==============================================================================

static
void RecoverInterruptedWrites( void )
{
    const xstring Directory = SaveDataTempRoot();
    DIR*          pDirectory = ::opendir( Directory );
    if( pDirectory == NULL )
    {
        return;
    }

    struct dirent* pEntry;
    while( ( pEntry = ::readdir( pDirectory ) ) != NULL )
    {
        if( !HasTempSuffix( pEntry->d_name ) )
        {
            continue;
        }

        const xstring Path = JoinPath( Directory, pEntry->d_name );
        struct stat   Info;
        if( ( ::stat( Path, &Info ) == 0 ) && S_ISREG( Info.st_mode ) )
        {
            ::unlink( Path );
        }
    }
    ::closedir( pDirectory );
}

//==============================================================================
//  IMPLEMENTATION
//==============================================================================

void SaveDataBackend_SetRootDirectory( const char* pRootDir )
{
    s_RootDirectory = pRootDir ? pRootDir : "";
}

//==============================================================================

SaveDataStatus SaveDataBackend::Init( void )
{
    SaveDataStatus Status = EnsureDirectory( SaveDataRoot() );
    if( Status != SaveDataStatus::Success )
    {
        return Status;
    }

    Status = EnsureDirectory( SaveDataTempRoot() );
    if( Status != SaveDataStatus::Success )
    {
        return Status;
    }

    RecoverInterruptedWrites();
    return SaveDataStatus::Success;
}

//==============================================================================

void SaveDataBackend::Kill( void )
{
}

//==============================================================================

SaveDataStatus SaveDataBackend::List( xarray<SaveDataFileInfo>& Files )
{
    Files.Clear();

    const xstring Directory = SaveDataRoot();
    DIR*          pDirectory = ::opendir( Directory );
    if( pDirectory == NULL )
    {
        return ( errno == ENOENT ) ? SaveDataStatus::Success : MapError( errno );
    }

    SaveDataStatus Status = SaveDataStatus::Success;
    for( ;; )
    {
        errno = 0;
        struct dirent* pEntry = ::readdir( pDirectory );
        if( pEntry == NULL )
        {
            if( errno != 0 )
            {
                Status = MapError( errno );
            }
            break;
        }

        const xstring Path = JoinPath( Directory, pEntry->d_name );
        struct stat   FileStat;
        if( ::stat( Path, &FileStat ) != 0 )
        {
            Status = MapError( errno );
            break;
        }
        if( !S_ISREG( FileStat.st_mode ) || HasTempSuffix( pEntry->d_name ) )
        {
            continue;
        }
        if( ( FileStat.st_size < 0 ) || ( FileStat.st_size > S32_MAX ) )
        {
            Status = SaveDataStatus::IoError;
            break;
        }

        SaveDataFileInfo& Info = Files.Append();
        Info.Name = pEntry->d_name;
        Info.Size = static_cast<s32>( FileStat.st_size );
    }

    if( ( ::closedir( pDirectory ) != 0 ) && ( Status == SaveDataStatus::Success ) )
    {
        Status = MapError( errno );
    }
    return Status;
}

//==============================================================================

SaveDataStatus SaveDataBackend::Read( const char* pName, xarray<u8>& Bytes )
{
    Bytes.Clear();
    if( !IsValidFileName( pName ) )
    {
        return SaveDataStatus::IoError;
    }

    const xstring Path = MakePath( pName );
    struct stat   Info;
    if( ::stat( Path, &Info ) != 0 )
    {
        return MapError( errno );
    }
    if( ( Info.st_size < 0 ) || ( Info.st_size > S32_MAX ) )
    {
        return SaveDataStatus::IoError;
    }

    const s32 FileDescriptor = ::open( Path, O_RDONLY | O_CLOEXEC );
    if( FileDescriptor < 0 )
    {
        return SaveDataStatus::IoError;
    }

    const s32 Size = static_cast<s32>( Info.st_size );
    Bytes.SetCount( Size );
    s32 Offset = 0;
    while( Offset < Size )
    {
        const sptr Count = ::read( FileDescriptor, Bytes.GetPtr() + Offset, Size - Offset );
        if( Count < 0 )
        {
            if( errno == EINTR )
            {
                continue;
            }
            break;
        }
        if( Count == 0 )
        {
            break;
        }
        Offset += static_cast<s32>( Count );
    }

    const s32 CloseResult = ::close( FileDescriptor );
    if( ( Offset != Size ) || ( CloseResult != 0 ) )
    {
        Bytes.Clear();
        return SaveDataStatus::IoError;
    }
    return SaveDataStatus::Success;
}

//==============================================================================

SaveDataStatus SaveDataBackend::WriteAtomic( const char* pName, const xarray<u8>& Bytes )
{
    if( !IsValidFileName( pName ) )
    {
        return SaveDataStatus::IoError;
    }

    const SaveDataStatus DirectoryStatus = EnsureDirectory( SaveDataRoot() );
    if( DirectoryStatus != SaveDataStatus::Success )
    {
        return DirectoryStatus;
    }

    const SaveDataStatus TempDirectoryStatus = EnsureDirectory( SaveDataTempRoot() );
    if( TempDirectoryStatus != SaveDataStatus::Success )
    {
        return TempDirectoryStatus;
    }

    const SaveDataStatus SpaceStatus = CheckAvailableSpace( Bytes.GetCount() );
    if( SpaceStatus != SaveDataStatus::Success )
    {
        return SpaceStatus;
    }

    const xstring TargetPath = MakePath( pName );
    const xstring TempPath   = MakeTempPath( pName );
    const s32 FileDescriptor = ::open( TempPath, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666 );
    if( FileDescriptor < 0 )
    {
        return SaveDataStatus::IoError;
    }

    const s32 Size = Bytes.GetCount();
    s32 Offset = 0;
    while( Offset < Size )
    {
        const sptr Count = ::write( FileDescriptor, Bytes.GetPtr() + Offset, Size - Offset );
        if( Count < 0 )
        {
            if( errno == EINTR )
            {
                continue;
            }
            break;
        }
        if( Count == 0 )
        {
            break;
        }
        Offset += static_cast<s32>( Count );
    }

    const xbool WriteOK = ( Offset == Size ) && ( ::fsync( FileDescriptor ) == 0 );
    const s32 CloseResult = ::close( FileDescriptor );
    if( !WriteOK || ( CloseResult != 0 ) )
    {
        ::unlink( TempPath );
        return SaveDataStatus::IoError;
    }

    if( ::rename( TempPath, TargetPath ) != 0 )
    {
        const s32 Error = errno;
        ::unlink( TempPath );
        return MapError( Error );
    }

    if( !SyncDirectory( SaveDataRoot() ) )
    {
        return SaveDataStatus::IoError;
    }
    return SaveDataStatus::Success;
}

//==============================================================================

SaveDataStatus SaveDataBackend::Delete( const char* pName )
{
    if( !IsValidFileName( pName ) )
    {
        return SaveDataStatus::IoError;
    }

    const xstring Path = MakePath( pName );
    if( ::unlink( Path ) != 0 )
    {
        const s32 Error = errno;
        if( ( Error == EISDIR ) || ( Error == EPERM ) )
        {
            struct stat Info;
            if( ( ::lstat( Path, &Info ) == 0 ) && S_ISDIR( Info.st_mode ) )
            {
                if( ::rmdir( Path ) == 0 )
                {
                    return SaveDataStatus::Success;
                }
                return MapError( errno );
            }
        }
        return MapError( Error );
    }
    return SaveDataStatus::Success;
}

//==============================================================================
