//==============================================================================
//
//  SaveDataMgr.cpp
//
//==============================================================================

//==============================================================================
//  INCLUDES
//==============================================================================

#include "SaveDataMgr.hpp"
#include "Backend/SaveDataBackend.hpp"
#include "SaveDataCodec.hpp"
#include "StateMgr/StateMgr.hpp"
#include "x_files/x_workers.hpp"

//==============================================================================
//  CONSTANTS
//==============================================================================

static const char* SETTINGS_FILE_NAME             = "AREA-51-SETTINGS";
static const char* PROFILE_FILE_PREFIX            = "AREA-51-PROFILE";
static const s32   SAVE_DATA_PROFILE_CAPACITY     = 32;
static const s32   SAVE_DATA_MAX_PENDING_REQUESTS = 16;

//==============================================================================
//  DATA
//==============================================================================

struct SaveDataMgr::Implementation
{
    struct Request
    {
        Request( void ) :
            Owner   ( NULL ),
            pCallback( NULL ),
            PlayerID( -1 )
        {
        }

        ~Request( void )
        {
            delete pCallback;
        }

        void*                Owner;
        CompletionCallback*  pCallback;
        SaveDataResult       Result;
        s32                  PlayerID;
        profile_info         ProfileInfo;
        player_profile       Profile;
        global_settings      Settings;
        xarray<profile_info> Profiles;
    };

    Implementation( void ) :
        Initialized      ( FALSE ),
        Job              ( HNULL ),
        CompletionPending( FALSE )
    {
        for( s32 i = 0; i < SM_PROFILE_COUNT; i++ )
        {
            SelectedProfiles[i].bDamaged     = FALSE;
            SelectedProfiles[i].ProfileID    = -1;
            SelectedProfiles[i].Hash         = 0;
            SelectedProfiles[i].CreationDate = 0;
            SelectedProfiles[i].ModifiedDate = 0;
        }
    }

    static void ProcessRequest( void* pData );
    static void StartNext     ( Implementation& State );
    static void Add           ( Implementation& State, Request& Request );

    SaveDataBackend      Backend;
    xbool                Initialized;
    xhandle              Job;
    xbool                CompletionPending;
    xarray<Request*>     Requests;
    xarray<profile_info> Profiles;
    profile_info         SelectedProfiles[SM_PROFILE_COUNT];
    SaveDataResult       LastResult;
};

SaveDataMgr g_SaveDataMgr;

//==============================================================================
//  HELPER FUNCTIONS
//==============================================================================

static
xstring GetProfileFileName( s32 ProfileID )
{
    return xstring( xfs( "%s%05d", PROFILE_FILE_PREFIX, ProfileID ) );
}

//==============================================================================

static
xbool ParseProfileID( const char* pName, s32& ProfileID )
{
    const s32 PrefixLength = x_strlen( PROFILE_FILE_PREFIX );
    if( !pName || ( x_strlen( pName ) != PrefixLength + 5 ) ||
        ( x_strncmp( pName, PROFILE_FILE_PREFIX, PrefixLength ) != 0 ) )
    {
        return FALSE;
    }

    s32 Value = 0;
    for( s32 i = 0; i < 5; i++ )
    {
        const char Digit = pName[PrefixLength + i];
        if( ( Digit < '0' ) || ( Digit > '9' ) )
        {
            return FALSE;
        }
        Value = Value * 10 + Digit - '0';
    }

    if( ( Value < 0 ) || ( Value >= SAVE_DATA_PROFILE_CAPACITY ) )
    {
        return FALSE;
    }

    ProfileID = Value;
    return TRUE;
}

//==============================================================================

static
SaveDataStatus ReadProfile( SaveDataBackend&      Backend,
                            const char*           pName,
                            player_profile&       Profile,
                            SaveDataProfileDates& Dates )
{
    xarray<u8> Bytes;
    const SaveDataStatus Status = Backend.Read( pName, Bytes );
    if( Status != SaveDataStatus::Success )
    {
        return Status;
    }

    xstring Error;
    if( !SaveDataCodec::DecodeProfile( Bytes, Profile, Dates, Error ) )
    {
        x_DebugMsg( "SaveDataMgr: Rejected profile: %s\n", (const char*)Error );
        return SaveDataStatus::Corrupt;
    }
    return SaveDataStatus::Success;
}

//==============================================================================

static
SaveDataStatus WriteProfile( SaveDataBackend&            Backend,
                             const char*                 pName,
                             const player_profile&       Profile,
                             const SaveDataProfileDates& Dates )
{
    xarray<u8> Bytes;
    xstring    Error;
    if( !SaveDataCodec::EncodeProfile( Profile, Dates, Bytes, Error ) )
    {
        x_DebugMsg( "SaveDataMgr: Rejected profile: %s\n", (const char*)Error );
        return SaveDataStatus::IoError;
    }
    return Backend.WriteAtomic( pName, Bytes );
}

//==============================================================================

static
SaveDataStatus ScanProfiles( SaveDataBackend& Backend, xarray<profile_info>& Profiles )
{
    xarray<SaveDataFileInfo> Files;
    const SaveDataStatus ListStatus = Backend.List( Files );
    if( ListStatus != SaveDataStatus::Success )
    {
        return ListStatus;
    }

    Profiles.Clear();
    Profiles.SetCapacity( SAVE_DATA_PROFILE_CAPACITY );
    for( s32 i = 0; i < Files.GetCount(); i++ )
    {
        s32 ProfileID = -1;
        if( !ParseProfileID( Files[i].Name, ProfileID ) )
        {
            continue;
        }

        profile_info Info = {};
        Info.ProfileID    = ProfileID;

        player_profile*      pProfile = new player_profile;
        SaveDataProfileDates Dates;
        const SaveDataStatus Status = ReadProfile( Backend, Files[i].Name, *pProfile, Dates );

        if( Status == SaveDataStatus::Success )
        {
            Info.CreationDate = Dates.CreationDate;
            Info.ModifiedDate = Dates.ModifiedDate;
            Info.bDamaged     = FALSE;
            Info.Name         = xwstring( pProfile->GetProfileName() );
            Info.Hash         = pProfile->GetHash();
        }
        else
        {
            Info.bDamaged = TRUE;
            Info.Name     = xwstring( xfs( "Profile %d", ProfileID + 1 ) );
            Info.Hash     = 0;
        }
        delete pProfile;

        s32 Index = 0;
        while( ( Index < Profiles.GetCount() ) && ( Profiles[Index].ProfileID < ProfileID ) )
        {
            Index++;
        }
        Profiles.Insert( Index, Info );
    }

    return SaveDataStatus::Success;
}

//==============================================================================

static
s32 FindFreeProfileID( const xarray<profile_info>& Profiles )
{
    xbool Used[SAVE_DATA_PROFILE_CAPACITY] = {};
    for( s32 i = 0; i < Profiles.GetCount(); i++ )
    {
        const s32 ID = Profiles[i].ProfileID;
        if( ( ID >= 0 ) && ( ID < SAVE_DATA_PROFILE_CAPACITY ) )
        {
            Used[ID] = TRUE;
        }
    }

    for( s32 ID = 0; ID < SAVE_DATA_PROFILE_CAPACITY; ID++ )
    {
        if( !Used[ID] )
        {
            return ID;
        }
    }
    return -1;
}

//==============================================================================
//  REQUEST PROCESSING
//==============================================================================

void SaveDataMgr::Implementation::ProcessRequest( void* pData )
{
    SaveDataMgr::Implementation::Request& Request = *(SaveDataMgr::Implementation::Request*)pData;
    SaveDataBackend Backend;
    Request.Result.Status = SaveDataStatus::IoError;

    if( Backend.Init() != SaveDataStatus::Success )
    {
        return;
    }

    switch( Request.Result.Operation )
    {
        case SaveDataOperation::RefreshProfiles:
        {
            Request.Result.Status = ScanProfiles( Backend, Request.Profiles );
        }
        break;

        case SaveDataOperation::CreateProfile:
        {
            Request.Result.Status = ScanProfiles( Backend, Request.Profiles );
            if( Request.Result.Status == SaveDataStatus::Success )
            {
                const s32 ProfileID = FindFreeProfileID( Request.Profiles );
                if( ProfileID < 0 )
                {
                    Request.Result.Status = SaveDataStatus::NoSpace;
                    break;
                }

                Request.Result.ProfileID      = ProfileID;
                Request.ProfileInfo.ProfileID = ProfileID;
                const u64 Now = eng_GetDate();
                const SaveDataProfileDates Dates = { Now, Now };
                Request.Result.Status =
                    WriteProfile( Backend, GetProfileFileName( ProfileID ), Request.Profile, Dates );
                if( Request.Result.Status == SaveDataStatus::Success )
                {
                    Request.Result.Status = ScanProfiles( Backend, Request.Profiles );
                }
            }
        }
        break;

        case SaveDataOperation::LoadProfile:
        {
            SaveDataProfileDates Dates;
            Request.Result.Status =
                ReadProfile( Backend, GetProfileFileName( Request.ProfileInfo.ProfileID ), Request.Profile, Dates );
            if( Request.Result.Status == SaveDataStatus::Success )
            {
                Request.ProfileInfo.CreationDate = Dates.CreationDate;
                Request.ProfileInfo.ModifiedDate = Dates.ModifiedDate;
            }
        }
        break;

        case SaveDataOperation::SaveProfile:
        {
            player_profile* pPrevious = new player_profile;
            SaveDataProfileDates Dates;
            const xstring Name = GetProfileFileName( Request.ProfileInfo.ProfileID );
            Request.Result.Status = ReadProfile( Backend, Name, *pPrevious, Dates );
            delete pPrevious;
            if( Request.Result.Status != SaveDataStatus::Success )
            {
                break;
            }

            Dates.ModifiedDate    = eng_GetDate();
            Request.Result.Status = WriteProfile( Backend, Name, Request.Profile, Dates );
            if( Request.Result.Status == SaveDataStatus::Success )
            {
                Request.Result.Status = ScanProfiles( Backend, Request.Profiles );
            }
        }
        break;

        case SaveDataOperation::DeleteProfile:
        {
            Request.Result.Status = Backend.Delete( GetProfileFileName( Request.ProfileInfo.ProfileID ) );
            if( Request.Result.Status == SaveDataStatus::Success )
            {
                Request.Result.Status = ScanProfiles( Backend, Request.Profiles );
            }
        }
        break;

        case SaveDataOperation::SaveSettings:
        {
            xarray<u8> Bytes;
            xstring    Error;
            if( !SaveDataCodec::EncodeSettings( Request.Settings, Bytes, Error ) )
            {
                Request.Result.Status = SaveDataStatus::IoError;
                break;
            }
            Request.Result.Status = Backend.WriteAtomic( SETTINGS_FILE_NAME, Bytes );
        }
        break;

        default:
        {
            Request.Result.Status = SaveDataStatus::IoError;
        }
        break;
    }
}

//==============================================================================

void SaveDataMgr::Implementation::StartNext( Implementation& State )
{
    if( State.Job.IsNonNull() || ( State.Requests.GetCount() == 0 ) )
    {
        return;
    }

    Request& Request = *State.Requests[0];
    if( !x_WorkerJobSubmit( ProcessRequest, &Request, "SaveData", State.Job ) )
    {
        Request.Result.Status   = SaveDataStatus::Busy;
        State.CompletionPending = TRUE;
    }
}

//==============================================================================

void SaveDataMgr::Implementation::Add( Implementation& State, Request& Request )
{
    if( State.Requests.GetCount() >= SAVE_DATA_MAX_PENDING_REQUESTS )
    {
        State.LastResult.Operation = Request.Result.Operation;
        State.LastResult.Status    = SaveDataStatus::Busy;
        State.LastResult.ProfileID = Request.Result.ProfileID;
        if( Request.pCallback )
        {
            Request.pCallback->Invoke();
        }
        delete &Request;
        return;
    }

    State.Requests.Append( &Request );
    StartNext( State );
}

//==============================================================================
//  IMPLEMENTATION
//==============================================================================

SaveDataMgr::SaveDataMgr( void ) :
    m_pImplementation( NULL )
{
}

//==============================================================================

SaveDataMgr::~SaveDataMgr( void )
{
    Kill();
    delete m_pImplementation;
    m_pImplementation = NULL;
}

//==============================================================================

void SaveDataMgr::Init( void )
{
    if( !m_pImplementation )
    {
        m_pImplementation = new Implementation;
    }
    if( m_pImplementation->Initialized )
    {
        return;
    }
    m_pImplementation->Initialized = ( m_pImplementation->Backend.Init() == SaveDataStatus::Success );
    m_pImplementation->Job         = xhandle( HNULL );
}

//==============================================================================

void SaveDataMgr::Kill( void )
{
    if( !m_pImplementation )
    {
        return;
    }
    if( m_pImplementation->Job.IsNonNull() )
    {
        x_WorkerJobWait( m_pImplementation->Job );
        x_WorkerJobRelease( m_pImplementation->Job );
        m_pImplementation->Job = xhandle( HNULL );
    }
    for( s32 i = 0; i < m_pImplementation->Requests.GetCount(); i++ )
    {
        delete m_pImplementation->Requests[i];
    }
    m_pImplementation->Requests.Clear();
    m_pImplementation->CompletionPending = FALSE;
    m_pImplementation->Backend.Kill();
    m_pImplementation->Initialized = FALSE;
}

//==============================================================================

void SaveDataMgr::Update( f32 DeltaTime )
{
    (void)DeltaTime;
    ASSERT( m_pImplementation && m_pImplementation->Initialized );
    Implementation::StartNext( *m_pImplementation );
    if( m_pImplementation->Job.IsNonNull() )
    {
        if( !x_WorkerJobIsDone( m_pImplementation->Job ) )
        {
            return;
        }

        x_WorkerJobWait( m_pImplementation->Job );
        x_WorkerJobRelease( m_pImplementation->Job );
        m_pImplementation->Job               = xhandle( HNULL );
        m_pImplementation->CompletionPending = TRUE;
    }

    if( !m_pImplementation->CompletionPending )
    {
        return;
    }
    m_pImplementation->CompletionPending = FALSE;

    Implementation::Request& Request = *m_pImplementation->Requests[0];
    m_pImplementation->LastResult    = Request.Result;

    if( Request.Result.Status == SaveDataStatus::Success )
    {
        switch( Request.Result.Operation )
        {
            case SaveDataOperation::RefreshProfiles:
            case SaveDataOperation::CreateProfile:
            case SaveDataOperation::SaveProfile:
            case SaveDataOperation::DeleteProfile:
            {
                m_pImplementation->Profiles = Request.Profiles;
            }
            break;

            default:
            {
            }
            break;
        }

        if( ( Request.Result.Operation == SaveDataOperation::LoadProfile ) && ( Request.PlayerID >= 0 ) &&
            ( Request.PlayerID < SM_PROFILE_COUNT ) )
        {
            g_StateMgr.GetPendingProfile() = Request.Profile;
            m_pImplementation->SelectedProfiles[Request.PlayerID] = Request.ProfileInfo;
        }
        else if( ( Request.Result.Operation == SaveDataOperation::CreateProfile ) && ( Request.PlayerID >= 0 ) &&
                 ( Request.PlayerID < SM_PROFILE_COUNT ) )
        {
            for( s32 i = 0; i < m_pImplementation->Profiles.GetCount(); i++ )
            {
                if( m_pImplementation->Profiles[i].ProfileID == Request.Result.ProfileID )
                {
                    m_pImplementation->SelectedProfiles[Request.PlayerID] = m_pImplementation->Profiles[i];
                    break;
                }
            }
        }
        else if( ( Request.Result.Operation == SaveDataOperation::SaveProfile ) && ( Request.PlayerID >= 0 ) &&
                 ( Request.PlayerID < SM_PROFILE_COUNT ) )
        {
            for( s32 i = 0; i < m_pImplementation->Profiles.GetCount(); i++ )
            {
                if( m_pImplementation->Profiles[i].ProfileID == Request.ProfileInfo.ProfileID )
                {
                    m_pImplementation->SelectedProfiles[Request.PlayerID] = m_pImplementation->Profiles[i];
                    break;
                }
            }
            player_profile& ActiveProfile = g_StateMgr.GetActiveProfile( Request.PlayerID );
            if( x_memcmp( &ActiveProfile, &Request.Profile, sizeof( ActiveProfile ) ) == 0 )
            {
                ActiveProfile.Checksum();
            }
        }
        else if( Request.Result.Operation == SaveDataOperation::DeleteProfile )
        {
            for( s32 i = 0; i < SM_PROFILE_COUNT; i++ )
            {
                if( m_pImplementation->SelectedProfiles[i].ProfileID == Request.ProfileInfo.ProfileID )
                {
                    m_pImplementation->SelectedProfiles[i].bDamaged     = FALSE;
                    m_pImplementation->SelectedProfiles[i].ProfileID    = -1;
                    m_pImplementation->SelectedProfiles[i].Hash         = 0;
                    m_pImplementation->SelectedProfiles[i].CreationDate = 0;
                    m_pImplementation->SelectedProfiles[i].ModifiedDate = 0;
                    m_pImplementation->SelectedProfiles[i].Name.Clear();
                }
            }
        }
        else if( Request.Result.Operation == SaveDataOperation::SaveSettings )
        {
            g_StateMgr.GetPendingSettings().Checksum();
            g_StateMgr.GetActiveSettings().Checksum();
        }
    }

    CompletionCallback* pCallback = Request.pCallback;
    Request.pCallback = NULL;
    m_pImplementation->Requests.Delete( 0 );
    delete &Request;
    Implementation::StartNext( *m_pImplementation );
    if( pCallback )
    {
        pCallback->Invoke();
    }
    delete pCallback;
}

//==============================================================================

xbool SaveDataMgr::LoadStartupSettings( void )
{
    ASSERT( m_pImplementation && m_pImplementation->Initialized );
    xarray<u8> Bytes;
    const SaveDataStatus ReadStatus = m_pImplementation->Backend.Read( SETTINGS_FILE_NAME, Bytes );
    if( ReadStatus != SaveDataStatus::Success )
    {
        return FALSE;
    }

    global_settings Settings;
    xstring         Error;
    if( !SaveDataCodec::DecodeSettings( Bytes, Settings, Error ) )
    {
        x_DebugMsg( "SaveDataMgr::LoadStartupSettings: Rejected settings: %s\n", (const char*)Error );
        return FALSE;
    }

    g_StateMgr.GetActiveSettings() = Settings;
    return TRUE;
}

//==============================================================================

void SaveDataMgr::RefreshProfiles( void )
{
    QueueRefreshProfiles( NULL, NULL );
}

//==============================================================================

void SaveDataMgr::CancelCallbacks( void* pOwner )
{
    for( s32 i = 0; i < m_pImplementation->Requests.GetCount(); i++ )
    {
        Implementation::Request& Request = *m_pImplementation->Requests[i];
        if( Request.Owner == pOwner )
        {
            delete Request.pCallback;
            Request.pCallback = NULL;
            Request.Owner     = NULL;
        }
    }
}

//==============================================================================

void SaveDataMgr::ClearCachedProfiles( void )
{
    m_pImplementation->Profiles.Clear();
}

//==============================================================================

xbool SaveDataMgr::IsBusy( void ) const
{
    return m_pImplementation &&
           ( ( m_pImplementation->Requests.GetCount() != 0 ) || m_pImplementation->Job.IsNonNull() );
}

//==============================================================================

const SaveDataResult& SaveDataMgr::GetLastResult( void ) const
{
    return m_pImplementation->LastResult;
}

//==============================================================================

profile_info& SaveDataMgr::GetProfileInfo( s32 PlayerID )
{
    ASSERT( ( PlayerID >= 0 ) && ( PlayerID < SM_PROFILE_COUNT ) );
    return m_pImplementation->SelectedProfiles[PlayerID];
}

//==============================================================================

void SaveDataMgr::GetProfileNames( xarray<profile_info*>& Result )
{
    Result.SetCount( 0 );
    for( s32 i = 0; i < m_pImplementation->Profiles.GetCount(); i++ )
    {
        Result.Append( &m_pImplementation->Profiles[i] );
    }
}

//==============================================================================

void SaveDataMgr::QueueRefreshProfiles( void* pOwner, CompletionCallback* pCallback )
{
    Implementation::Request* pRequest = new Implementation::Request;
    pRequest->Owner            = pOwner;
    pRequest->pCallback        = pCallback;
    pRequest->Result.Operation = SaveDataOperation::RefreshProfiles;
    Implementation::Add( *m_pImplementation, *pRequest );
}

//==============================================================================

void SaveDataMgr::QueueCreateProfile( s32 PlayerID, void* pOwner, CompletionCallback* pCallback )
{
    ASSERT( ( PlayerID >= 0 ) && ( PlayerID < SM_PROFILE_COUNT ) );
    Implementation::Request* pRequest = new Implementation::Request;
    Implementation::Request& Request  = *pRequest;
    Request.Owner            = pOwner;
    Request.pCallback        = pCallback;
    Request.PlayerID         = PlayerID;
    Request.Profile          = g_StateMgr.GetPendingProfile();
    Request.Result.Operation = SaveDataOperation::CreateProfile;
    Implementation::Add( *m_pImplementation, Request );
}

//==============================================================================

void SaveDataMgr::QueueProfileOperation( SaveDataOperation   Operation,
                                         const profile_info& Info,
                                         s32                 PlayerID,
                                         void*               pOwner,
                                         CompletionCallback* pCallback )
{
    Implementation::Request* pRequest = new Implementation::Request;
    Implementation::Request& Request  = *pRequest;
    Request.Owner            = pOwner;
    Request.pCallback        = pCallback;
    Request.PlayerID         = PlayerID;
    Request.ProfileInfo      = Info;
    Request.Result.Operation = Operation;
    Request.Result.ProfileID = Info.ProfileID;
    if( Operation == SaveDataOperation::SaveProfile )
    {
        Request.Profile = g_StateMgr.GetPendingProfile();
    }
    Implementation::Add( *m_pImplementation, Request );
}

//==============================================================================

void SaveDataMgr::QueueSaveSettings( void* pOwner, CompletionCallback* pCallback )
{
    Implementation::Request* pRequest = new Implementation::Request;
    Implementation::Request& Request  = *pRequest;
    Request.Owner            = pOwner;
    Request.pCallback        = pCallback;
    Request.Settings         = g_StateMgr.GetPendingSettings();
    Request.Result.Operation = SaveDataOperation::SaveSettings;
    Implementation::Add( *m_pImplementation, Request );
}

//==============================================================================

void SaveDataMgr::QueueProfileSnapshot( const profile_info& Info,
                                        s32                 PlayerID,
                                        const player_profile& Profile,
                                        void*               pOwner,
                                        CompletionCallback* pCallback )
{
    ASSERT( ( PlayerID >= 0 ) && ( PlayerID < SM_PROFILE_COUNT ) );
    Implementation::Request* pRequest = new Implementation::Request;
    Implementation::Request& Request  = *pRequest;
    Request.Owner            = pOwner;
    Request.pCallback        = pCallback;
    Request.PlayerID         = PlayerID;
    Request.ProfileInfo      = Info;
    Request.Profile          = Profile;
    Request.Result.Operation = SaveDataOperation::SaveProfile;
    Request.Result.ProfileID = Info.ProfileID;
    Implementation::Add( *m_pImplementation, Request );
}
