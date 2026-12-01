//==============================================================================
//
//  SaveDataMgr.hpp
//
//==============================================================================

#ifndef SAVE_DATA_MGR_HPP
#define SAVE_DATA_MGR_HPP

//==============================================================================
//  INCLUDES
//==============================================================================

#include "SaveDataTypes.hpp"
#include "StateMgr/PlayerProfile.hpp"

//==============================================================================
//  SAVE DATA MGR
//==============================================================================

class SaveDataMgr
{
public:

                         SaveDataMgr          ( void );
                        ~SaveDataMgr          ( void );

    void                 Init                 ( void );
    void                 Kill                 ( void );
    void                 Update               ( f32 DeltaTime );
    xbool                LoadStartupSettings  ( void );
    void                 RefreshProfiles      ( void );

    template< class TYPE >
    void RefreshProfiles( TYPE* pObject, void (TYPE::*pMethod)(void) )
    {
        QueueRefreshProfiles( pObject, Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void CreateProfile( s32 PlayerID,
                        TYPE* pObject,
                        void (TYPE::*pMethod)(void) )
    {
        QueueCreateProfile( PlayerID, pObject, Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void LoadProfile( const profile_info& Info,
                      s32 PlayerID,
                      TYPE* pObject,
                      void (TYPE::*pMethod)(void) )
    {
        QueueProfileOperation( SaveDataOperation::LoadProfile,
                               Info, PlayerID, pObject,
                               Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void SaveProfile( const profile_info& Info,
                      s32 PlayerID,
                      TYPE* pObject,
                      void (TYPE::*pMethod)(void) )
    {
        QueueProfileOperation( SaveDataOperation::SaveProfile,
                               Info, PlayerID, pObject,
                               Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void SaveProfileSnapshot( const profile_info& Info,
                              s32 PlayerID,
                              const player_profile& Profile,
                              TYPE* pObject,
                              void (TYPE::*pMethod)(void) )
    {
        QueueProfileSnapshot( Info, PlayerID, Profile, pObject, Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void OverwriteProfile( const profile_info& Info,
                           s32 PlayerID,
                           TYPE* pObject,
                           void (TYPE::*pMethod)(void) )
    {
        SaveProfile( Info, PlayerID, pObject, pMethod );
    }

    template< class TYPE >
    void DeleteProfile( const profile_info& Info,
                        TYPE* pObject,
                        void (TYPE::*pMethod)(void) )
    {
        QueueProfileOperation( SaveDataOperation::DeleteProfile,
                               Info, -1, pObject,
                               Bind( pObject, pMethod ) );
    }

    template< class TYPE >
    void SaveSettings( TYPE* pObject,
                       void (TYPE::*pMethod)(void) )
    {
        QueueSaveSettings( pObject, Bind( pObject, pMethod ) );
    }

    void                  CancelCallbacks      ( void* pOwner );
    void                  ClearCachedProfiles  ( void );
    xbool                 IsBusy               ( void ) const;
    const SaveDataResult& GetLastResult        ( void ) const;
    profile_info&         GetProfileInfo       ( s32 PlayerID );
    void                  GetProfileNames      ( xarray<profile_info*>& Result );

private:

    struct Implementation;

    struct CompletionCallback
    {
        virtual ~CompletionCallback() {}
        virtual void Invoke() = 0;
    };

    template< class TYPE >
    struct MemberCallback : CompletionCallback
    {
        MemberCallback( TYPE* pObject, void (TYPE::*pMethod)(void) ) :
            m_pObject( pObject ),
            m_pMethod( pMethod )
        {
        }

        void Invoke() override
        {
            (m_pObject->*m_pMethod)();
        }

        TYPE* m_pObject;
        void (TYPE::*m_pMethod)(void);
    };

    template< class TYPE >
    static CompletionCallback* Bind( TYPE* pObject, void (TYPE::*pMethod)(void) )
    {
        return new MemberCallback<TYPE>( pObject, pMethod );
    }

    void QueueRefreshProfiles  ( void* pOwner,
                                 CompletionCallback* pCallback );
    void QueueCreateProfile    ( s32 PlayerID,
                                 void* pOwner,
                                 CompletionCallback* pCallback );
    void QueueProfileOperation ( SaveDataOperation Operation,
                                 const profile_info& Info,
                                 s32 PlayerID,
                                 void* pOwner,
                                 CompletionCallback* pCallback );
    void QueueProfileSnapshot  ( const profile_info&  Info,
                                 s32                  PlayerID,
                                 const player_profile& Profile,
                                 void*                pOwner,
                                 CompletionCallback*  pCallback );
    void QueueSaveSettings     ( void* pOwner,
                                 CompletionCallback* pCallback );

    Implementation* m_pImplementation;
};

//==============================================================================
extern SaveDataMgr g_SaveDataMgr;
//==============================================================================

//==============================================================================
#endif // SAVE_DATA_MGR_HPP
//==============================================================================
