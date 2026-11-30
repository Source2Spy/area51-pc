//==============================================================================
//
//  dlg_lore_menu.cpp
//
//==============================================================================

//==============================================================================
//  INCLUDES
//==============================================================================

#include "Entropy.hpp"

#include "UI/ui_font.hpp"
#include "UI/ui_manager.hpp"
#include "UI/ui_control.hpp"
#include "UI/ui_combo.hpp"
#include "UI/ui_button.hpp"
#include "UI/ui_blankbox.hpp"
#include "UI/ui_textbox.hpp"

#include "dlg_LoreMenu.hpp"
#include "StateMgr/StateMgr.hpp"
#include "StringMgr/StringMgr.hpp"
#include "StateMgr/MapList.hpp"
#include "StateMgr/LoreList.hpp"
#include "MoviePlayer/MoviePlayer.hpp"

//==============================================================================
//  ENUMS
//==============================================================================

enum controls
{   
    IDC_LORE_MAIN,
    IDC_LORE_DETAILS,
    IDC_LORE_SELECT,
    IDC_LORE_BUTTON_1,
    IDC_LORE_BUTTON_2,
    IDC_LORE_BUTTON_3,
    IDC_LORE_BUTTON_4,
    IDC_LORE_BUTTON_5,
    IDC_LORE_TEXT_1,
    IDC_LORE_TEXT_2,
    IDC_LORE_TEXT_3,
    IDC_LORE_TEXTBOX,
};

//==============================================================================
//  DATA
//==============================================================================

ui_manager::control_tem LoreMenuControls[] = 
{
    // Frames.

    { IDC_LORE_SELECT,   "IDS_NULL",         "combo",      108,  40, 280,  40, 0, 0, 5, 1, ui_win::WF_VISIBLE },

    { IDC_LORE_MAIN,     "IDS_LORE_VAULT",   "blankbox",    40,  80, 416, 144, 0, 0, 0, 0, ui_win::WF_VISIBLE },
    { IDC_LORE_BUTTON_1, "IDS_NULL",         "button",      56, 130,  64,  64, 0, 1, 1, 1, ui_win::WF_VISIBLE },
    { IDC_LORE_BUTTON_2, "IDS_NULL",         "button",     136, 130,  64,  64, 1, 1, 1, 1, ui_win::WF_VISIBLE },
    { IDC_LORE_BUTTON_3, "IDS_NULL",         "button",     216, 130,  64,  64, 2, 1, 1, 1, ui_win::WF_VISIBLE },
    { IDC_LORE_BUTTON_4, "IDS_NULL",         "button",     296, 130,  64,  64, 3, 1, 1, 1, ui_win::WF_VISIBLE },
    { IDC_LORE_BUTTON_5, "IDS_NULL",         "button",     376, 130,  64,  64, 4, 1, 1, 1, ui_win::WF_VISIBLE },

    { IDC_LORE_DETAILS,  "IDS_LORE_DETAILS", "blankbox",    40, 240, 416,  94, 0, 0, 0, 0, ui_win::WF_VISIBLE },
    { IDC_LORE_TEXT_1,   "IDS_NULL",         "text",        48, 262, 400,  94, 0, 0, 0, 0, ui_win::WF_VISIBLE },
    { IDC_LORE_TEXT_2,   "IDS_NULL",         "text",        48, 278,  90,  16, 0, 0, 0, 0, ui_win::WF_VISIBLE },
    { IDC_LORE_TEXT_3,   "IDS_NULL",         "text",        48, 294,  90,  16, 0, 0, 0, 0, ui_win::WF_VISIBLE },

    { IDC_LORE_TEXTBOX,  "IDS_NULL",         "textbox",     60, 240, 376,  93, 0, 2, 5, 1, ui_win::WF_VISIBLE },

};

//------------------------------------------------------------------------------

ui_manager::dialog_tem LoreMenuDialog =
{
    "IDS_LORE_MENU_TITLE",
    5, 9,
    sizeof(LoreMenuControls)/sizeof(ui_manager::control_tem),
    &LoreMenuControls[0],
    0
};

//==============================================================================

//  REGISTRATION
//==============================================================================

void dlg_lore_menu_register( ui_manager* pManager )
{
    pManager->RegisterDialogClass( "lore main", &LoreMenuDialog, &dlg_lore_menu_factory );
}

//==============================================================================

ui_win* dlg_lore_menu_factory( s32 UserID, ui_manager* pManager, ui_manager::dialog_tem* pDialogTem, const irect& Position, ui_win* pParent, s32 Flags, void* pUserData )
{
    dlg_lore_menu* pDialog = new dlg_lore_menu;
    pDialog->Create( UserID, pManager, pDialogTem, Position, pParent, Flags, pUserData );

    return pDialog;
}

//==============================================================================
//  IMPLEMENTATION
//==============================================================================

dlg_lore_menu::dlg_lore_menu( void )
    : m_bBackgroundMovieSuspended( FALSE )
{
}

//==============================================================================

dlg_lore_menu::~dlg_lore_menu( void )
{
    Destroy();
}

//==============================================================================

xbool dlg_lore_menu::Create( s32                        UserID,
                             ui_manager*                pManager,
                             ui_manager::dialog_tem*    pDialogTem,
                             const irect&               Position,
                             ui_win*                    pParent,
                             s32                        Flags,
                             void*                      pUserData )
{
    xbool   Success = FALSE;

    (void)pUserData;

    ASSERT( pManager );

    // Do dialog creation
    Success = ui_dialog::Create( UserID, pManager, pDialogTem, Position, pParent, Flags );

    m_CurrHL = 0;

    // load bitmaps
    m_LoreIconID[LORE_TYPE_VIDEO]   = g_UiMgr->LoadBitmap( "LoreVideo",  "LORE/INTERFACE/UI_LOREVIDEO.XBMP"   );
    m_LoreIconID[LORE_TYPE_AUDIO]   = g_UiMgr->LoadBitmap( "LoreAudio",  "VARIANTS/COMMON/LORE/INTERFACE/UI_LOREAUDIO.XBMP"   );
    m_LoreIconID[LORE_TYPE_STILL]   = g_UiMgr->LoadBitmap( "LoreStill",  "LORE/INTERFACE/UI_LORESTILL.XBMP"   );
    m_LoreIconID[LORE_TYPE_TEXT]    = g_UiMgr->LoadBitmap( "LoreText",   "LORE/INTERFACE/UI_LORETEXT.XBMP"    );
    m_LoreIconID[LORE_TYPE_UNKNOWN] = g_UiMgr->LoadBitmap( "LoreNull",   "VARIANTS/COMMON/LORE/INTERFACE/UI_LOREUNKNOWN.XBMP" );

    // set up nav text 
    xwstring navText(g_StringTableMgr( "ui", "IDS_NAV_BACK" ));
    SetNavText( navText );
    // setup lore main box
    m_pLoreMain = static_cast<ui_blankbox*>( FindChildByID( IDC_LORE_MAIN ) );
    m_pLoreMain->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreMain->SetFlag(ui_win::WF_STATIC, TRUE);
    m_pLoreMain->SetBackgroundColor( xcolor (39,117,28,128) );
    m_pLoreMain->SetHasTitleBar( TRUE );
    m_pLoreMain->SetLabelColor( xcolor(255,252,204,255) );
    m_pLoreMain->SetTitleBarColor( xcolor(19,59,14,196) );

    // setup lore details box
    m_pLoreDetails = static_cast<ui_blankbox*>( FindChildByID( IDC_LORE_DETAILS ) );
    m_pLoreDetails->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreDetails->SetBackgroundColor( xcolor (39,117,28,128) );
    m_pLoreDetails->SetFlag(ui_win::WF_STATIC, TRUE);
    m_pLoreDetails->SetHasTitleBar( TRUE );
    m_pLoreDetails->SetLabelColor( xcolor(255,252,204,255) );
    m_pLoreDetails->SetTitleBarColor( xcolor(19,59,14,196) );

    // set up textbox
    m_pTextBox = static_cast<ui_textbox*>( FindChildByID( IDC_LORE_TEXTBOX ) );
    
    m_pTextBox->SetFlag( ui_win::WF_VISIBLE, FALSE );
    m_pTextBox->SetFlag( ui_win::WF_DISABLED, TRUE );
    m_pTextBox->SetExitOnBack( TRUE );
    m_pTextBox->SetExitOnSelect( TRUE );
    m_pTextBox->SetBackgroundColor( xcolor (39,117,28,128) );
    m_pTextBox->DisableFrame();
    m_pTextBox->SetLabelFlags( ui_font::h_left|ui_font::v_top );
    
    // set up lore combo
    m_pLoreSelect   = static_cast<ui_combo*>( FindChildByID( IDC_LORE_SELECT ) );
    m_pLoreSelect   ->SetNavFlags( ui_combo::CB_CHANGE_ON_NAV | ui_combo::CB_CHANGE_ON_SELECT | ui_combo::CB_NOTIFY_PARENT );
    m_pLoreSelect   ->SetFlag(ui_win::WF_VISIBLE, FALSE);

    // get the active player profile
    player_profile& Profile = g_StateMgr.GetActiveProfile( 0 );

    for( s32 i = 0; i < g_MapList.GetCount() && m_pLoreSelect->GetItemCount() < NUM_VAULTS; i++ )
    {
        const map_entry& Entry = *g_MapList.GetByIndex( i );
        // check if of the correct game type
        if( Entry.GetGameType() != GAME_CAMPAIGN || Entry.GetMapID() >= 2000 )
        {
            continue;
        }

        // look up the vault by the mapID
        s32 VaultIndex;
        const lore_vault* pVault = g_LoreList.FindVaultByMapID( Entry.GetMapID(), VaultIndex );
        if( !pVault || !Profile.GetLoreAcquired( VaultIndex, -1 ) )
        {
            continue;
        }

        // add an entry to the list
        xwstring DisplayName;
        if( !DecodeFontText( Entry.GetDisplayName(), DisplayName ) )
        {
            x_DebugMsg( "Lore menu: skipping map ID %d with invalid UTF-8 name.\n", Entry.GetMapID() );
            continue;
        }
        m_pLoreSelect->AddItem( DisplayName, reinterpret_cast<uaddr>( pVault ), VaultIndex );
    }

    // set up buttons
    m_pLoreButton[0]  = static_cast<ui_button*>( FindChildByID( IDC_LORE_BUTTON_1 ) );
    m_pLoreButton[1]  = static_cast<ui_button*>( FindChildByID( IDC_LORE_BUTTON_2 ) );
    m_pLoreButton[2]  = static_cast<ui_button*>( FindChildByID( IDC_LORE_BUTTON_3 ) );
    m_pLoreButton[3]  = static_cast<ui_button*>( FindChildByID( IDC_LORE_BUTTON_4 ) );
    m_pLoreButton[4]  = static_cast<ui_button*>( FindChildByID( IDC_LORE_BUTTON_5 ) );

    m_pLoreButton[0]  ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreButton[1]  ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreButton[2]  ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreButton[3]  ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreButton[4]  ->SetFlag(ui_win::WF_VISIBLE, FALSE);


    // set up server info text
    m_pLoreLine1    = static_cast<ui_text*>( FindChildByID( IDC_LORE_TEXT_1 ) );
    m_pLoreLine2    = static_cast<ui_text*>( FindChildByID( IDC_LORE_TEXT_2 ) );
    m_pLoreLine3    = static_cast<ui_text*>( FindChildByID( IDC_LORE_TEXT_3 ) );
    
    m_pLoreLine1    ->UseSmallText( TRUE );
    m_pLoreLine2    ->UseSmallText( TRUE );
    m_pLoreLine3    ->UseSmallText( TRUE );

    m_pLoreLine1    ->SetLabelFlags( ui_font::h_left|ui_font::v_top );
    m_pLoreLine2    ->SetLabelFlags( ui_font::h_left|ui_font::v_top );
    m_pLoreLine3    ->SetLabelFlags( ui_font::h_left|ui_font::v_top );

    m_pLoreLine1    ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreLine2    ->SetFlag(ui_win::WF_VISIBLE, FALSE);
    m_pLoreLine3    ->SetFlag(ui_win::WF_VISIBLE, FALSE);

    m_pLoreLine1    ->SetFlag(ui_win::WF_STATIC, TRUE);
    m_pLoreLine2    ->SetFlag(ui_win::WF_STATIC, TRUE);
    m_pLoreLine3    ->SetFlag(ui_win::WF_STATIC, TRUE);

    m_pLoreLine1    ->SetLabelColor( xcolor(255,252,204,255) );
    m_pLoreLine2    ->SetLabelColor( xcolor(255,252,204,255) );
    m_pLoreLine3    ->SetLabelColor( xcolor(255,252,204,255) );


    if( m_pLoreSelect->GetItemCount() > 0 )
    {
        m_pLoreSelect->SetSelection( 0 );
        PopulateLoreDetails( TRUE );
        Profile.ClearNewLoreUnlocked();
        Profile.Checksum();
    }

    // Initialize popup
    m_PopUp = NULL;

    // Initialize icon scaling
    m_scaleCount        = 0.0f;
    m_bScreenIsOn       = FALSE;
    m_bScaleDown        = FALSE;
    m_bCycleBitmap      = FALSE;
    m_bFullScreenMode   = FALSE;
    m_CurrentType       = LORE_TYPE_UNKNOWN;
    
    // initialize screen scaling
    InitScreenScaling( Position );

    // make the dialog active
    m_State = DIALOG_STATE_ACTIVE;

    // Return success code
    return Success;
}

//==============================================================================

void dlg_lore_menu::Destroy( void )
{
    RestoreBackgroundMovie();

    ui_dialog::Destroy();

    // kill screen wipe
    g_UiMgr->ResetScreenWipe();

    // unload lore bitmaps
    g_UiMgr->UnloadBitmap( "LoreVideo" );
    g_UiMgr->UnloadBitmap( "LoreAudio" );
    g_UiMgr->UnloadBitmap( "LoreStill" );
    g_UiMgr->UnloadBitmap( "LoreText" );
    g_UiMgr->UnloadBitmap( "LoreNull" );
    g_UiMgr->UnloadBitmap( "Still" );
}

//==============================================================================

void dlg_lore_menu::Render( s32 ox, s32 oy )
{
    const s32 offset = static_cast<s32>( g_UiMgr->GetAlphaTime() * 60.0f ) % 10;
    static s32 gap      =  9;
    static s32 width    =  4;

    irect rb;
    
    // render transparent screen
    rb.l = m_CurrPos.l + 22;
    rb.t = m_CurrPos.t;
    rb.r = m_CurrPos.r - 23;
    rb.b = m_CurrPos.b;

    g_UiMgr->RenderGouraudRect(rb, xcolor(56,115,58,64),
                                   xcolor(56,115,58,64),
                                   xcolor(56,115,58,64),
                                   xcolor(56,115,58,64),FALSE);


    // render the screen bars
    s32 y = rb.t + offset;    

    while (y < rb.b)
    {
        irect bar;

        if ((y+width) > rb.b)
        {
            bar.Set(rb.l, y, rb.r, rb.b);
        }
        else
        {
            bar.Set(rb.l, y, rb.r, y+width);
        }

        // draw the bar
        g_UiMgr->RenderGouraudRect(bar, xcolor(56,115,58,30),
                                        xcolor(56,115,58,30),
                                        xcolor(56,115,58,30),
                                        xcolor(56,115,58,30),FALSE);

        y+=gap;
    }

    xbool const IsTextBoxVisible = (m_pTextBox->GetFlags( ui_win::WF_VISIBLE ) != 0);
    if( IsTextBoxVisible )
    {
        m_pTextBox->SetFlag( ui_win::WF_VISIBLE, FALSE );
    }

    // render the normal dialog stuff
    ui_dialog::Render( ox, oy );

    if( IsTextBoxVisible )
    {
        m_pTextBox->SetFlag( ui_win::WF_VISIBLE, TRUE );
    }

    // render the glow bar
    g_UiMgr->RenderGlowBar();

    // Dim the menu behind the item preview.
    if( m_bScreenIsOn )
    {
        irect const UserBounds = g_UiMgr->GetUserBounds( m_UserID );
        g_UiMgr->RenderRect( UserBounds, xcolor( 0, 0, 0, static_cast<u8>( 205.0f * m_PreviewAmount ) ), FALSE );
    }

    // render full screen?
    if( m_bFullScreenMode )
    {
        irect r = g_UiMgr->GetUserBounds( g_UiUserID );
        m_pManager->RenderBitmap( m_StillBitmapID, r, XCOLOR_WHITE );
        return;
    }

    // render the popup screen (if any)
    if( m_bScreenIsOn )
    {                    
        // render border
        g_UiMgr->RenderRect( m_DrawPos, xcolor(255,252,204,255), FALSE );

        irect r = m_DrawPos;
        r.Deflate( 2, 2 );

        xbool const IsMedia = (m_CurrentType == LORE_TYPE_VIDEO) || (m_CurrentType == LORE_TYPE_AUDIO);
        if( (m_PreviewAmount < 1.0f) || (IsMedia && !m_bBackgroundMovieSuspended) )
        {
            m_pManager->RenderBitmap( m_pSelectedIcon->GetBitmap(), r, xcolor(255,252,204,255) );
        }

        if( IsMedia )
        {
            if( m_bBackgroundMovieSuspended && Movie.IsPlaying() )
            {
                Movie.Render( TRUE );
            }
        }
        else if( m_PreviewAmount > 0.0f )
        {
            // change the bitmap
            if( m_bCycleBitmap )
            {
                m_bCycleBitmap = FALSE;
                g_UiMgr->UnloadBitmap( "Still" );
                if( m_CurrentType == LORE_TYPE_TEXT )
                {
                    m_StillBitmapID = g_UiMgr->LoadBitmap( "Still", xfs( "LORE/IMAGES/%s.xbmp", m_FileName ) );
                }
                else
                {
                    m_StillBitmapID = g_UiMgr->LoadBitmap( "Still", xfs( "LORE/GALLERY/%s%d.xbmp", m_FileName, m_CurrItem+1 ) );
                }
            }
            m_pManager->RenderBitmap( m_StillBitmapID, r, xcolor( 255, 255, 255, static_cast<u8>( 255.0f * m_PreviewAmount ) ) );
        }

        if( IsTextBoxVisible )
        {
            m_pTextBox->Render( m_Position.l + ox, m_Position.t + oy );
        }
    }
}


//==============================================================================

void dlg_lore_menu::OnNavigate( ui_win* pWin, ui_navigation Code, s32 Presses, s32 Repeats, xbool WrapX, xbool WrapY )
{
    // only allow navigation if active
    if( m_State == DIALOG_STATE_ACTIVE )
    {
        if( pWin == m_pLoreSelect )
        {
            switch( Code )
            {
                case ui_navigation::Left:
                case ui_navigation::Right:
                {
                    PopulateLoreDetails( TRUE );
                    return;
                }
            }
        }
        ui_dialog::OnNavigate( pWin, Code, Presses, Repeats, WrapX, WrapY );
    }
    else if( (m_State == DIALOG_STATE_ACTIVATE) && (m_scaleCount == 0) )
    {
        // check for cycling images
        if ( m_CurrentType == LORE_TYPE_STILL )
        {
            if( m_NumItems > 1 )
            {
                switch( Code )
                {
                    case ui_navigation::Left:
                    {
                        if( --m_CurrItem < 0 )
                        {
                            m_CurrItem = m_NumItems-1;
                        }
                    }
                    break;

                    case ui_navigation::Right:
                    {
                        if( ++m_CurrItem == m_NumItems )
                        {
                            m_CurrItem = 0;
                        }
                    }
                    break;

                    default:
                    {
                        return;
                    }
                    break;
                }

                // change the bitmap
                m_bCycleBitmap = TRUE;

                // change the text
                m_pTextBox->SetLabel( g_StringTableMgr( "lore", xfs( "%s_%d", m_FullDesc, m_CurrItem+1 ) ) );
            }
        }
    }
}

//==============================================================================

void dlg_lore_menu::OnNotify( ui_notification const& Event )
{
    (void)Event.m_pText;

    if( Event.m_pSender == m_pLoreSelect )
    {
        if( Event.m_Type == ui_notification_type::ComboSelectionChanged )
        {
            if( m_State == DIALOG_STATE_ACTIVE )
            {
                PopulateLoreDetails( TRUE );
            }
        }
    }
}

//==============================================================================

void dlg_lore_menu::OnAccept( ui_win* pWin )
{
    if ( m_State == DIALOG_STATE_ACTIVATE )
    {
        if( m_scaleCount || m_bFullScreenMode || m_bBackgroundMovieSuspended )
        {
            return;
        }

        if( (m_CurrentType == LORE_TYPE_VIDEO) || (m_CurrentType == LORE_TYPE_AUDIO) )
        {
            g_StateMgr.DisableBackgoundMovie();
            m_bBackgroundMovieSuspended = TRUE;
            if( !Movie.Open( m_FileName, FALSE, TRUE ) )
            {
                RestoreBackgroundMovie();
                g_AudioMgr.Play( "InvalidEntry" );
                return;
            }
        }
        else if( (m_CurrentType == LORE_TYPE_STILL) || (m_CurrentType == LORE_TYPE_TEXT) )
        {
            m_bFullScreenMode = TRUE;
        }
        else
        {
            return;
        }

        SetNavText( g_StringTableMgr( "ui", "IDS_NAV_BACK" ) );
        g_AudioMgr.Play( "Select_Norm" );
        return;
    }

    if ( m_State == DIALOG_STATE_ACTIVE )
    {
        if( pWin == m_pLoreSelect )
        {
            // change selected vault
            PopulateLoreDetails( TRUE );
            return;
        }

        for( s32 i = 0; i < 5; i++ )
        {
            ui_button* pButton = m_pLoreButton[i];
            if( pWin != pButton )
            {
                continue;
            }

            const lore_entry* pEntry = g_LoreList.Find( pButton->GetData() );
            if( !pEntry || pButton->GetBitmap() == m_LoreIconID[LORE_TYPE_UNKNOWN] )
            {
                g_AudioMgr.Play( "InvalidEntry" );
                return;
            }

            m_pSelectedIcon = pButton;
            m_CurrentType = pEntry->LoreType;
            x_strcpy( m_FileName, pEntry->FileName );
            x_strcpy( m_FullDesc, pEntry->FullDesc );
            m_NumItems = pEntry->NumItems;
            m_CurrItem = 0;

            g_AudioMgr.Play( "Select_Norm" );
            m_State = DIALOG_STATE_ACTIVATE;
            InitIconScaling( FALSE );
            return;
        }
    }
}

//==============================================================================

void dlg_lore_menu::OnCancel( ui_win* pWin )
{
    (void)pWin;

    // check if we're scaling an icon
    if( m_scaleCount )
    {
        return;
    }

    switch( m_State )
    {
        case DIALOG_STATE_ACTIVE:
        {
            // exit main dialog
            g_AudioMgr.Play("Backup");
            m_State = DIALOG_STATE_BACK;
        }
        break;

        case DIALOG_STATE_ACTIVATE:
        {
            if( m_bFullScreenMode )
            {
                // exit full screen mode
                m_bFullScreenMode = FALSE;
                xwstring navText(g_StringTableMgr( "ui", "IDS_NAV_SELECT" ));
                navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
                SetNavText( navText );
            }
            else
            {
                // exit sub menu / movie player
                InitIconScaling( TRUE );
            }
            g_AudioMgr.Play("Backup");
        }
        break;
    }
    
}

//==============================================================================

void dlg_lore_menu::OnPointerDown( ui_win* pWin, s32 x, s32 y )
{
    if( m_bFullScreenMode )
    {
        // exit full screen mode
        m_bFullScreenMode = FALSE;
        xwstring navText(g_StringTableMgr( "ui", "IDS_NAV_SELECT" ));
        navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
        SetNavText( navText );
        g_AudioMgr.Play("Backup");
        return;
        
    }

    if( m_bScreenIsOn && !m_bFullScreenMode && (m_scaleCount == 0) )
    {
        if( m_DrawPos.PointInRect( x, y ) )
        {
            // Click on popup image - go full screen
            OnAccept( pWin );
        }
        else
        {
            // Click outside popup - close it
            g_AudioMgr.Play("Backup");
            InitIconScaling( TRUE );
        }
        return;
    }
    ui_dialog::OnPointerDown( pWin, x, y );
}

//==============================================================================

void dlg_lore_menu::OnUpdate ( ui_win* pWin, f32 DeltaTime )
{
    (void)pWin;
    (void)DeltaTime;

    s32 highLight = -1;

    // scale window if necessary
    if( g_UiMgr->IsScreenScaling() )
    {
        if( UpdateScreenScaling( DeltaTime ) == FALSE && m_pLoreSelect->GetItemCount() > 0 )
        {
            // turn on the controls
            m_pLoreMain      ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreDetails   ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreSelect    ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreButton[0] ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreButton[1] ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreButton[2] ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreButton[3] ->SetFlag( ui_win::WF_VISIBLE, TRUE );
            m_pLoreButton[4] ->SetFlag( ui_win::WF_VISIBLE, TRUE );

            GotoControl( m_pLoreSelect );
            irect Pos = m_pLoreSelect->GetPosition();
            Pos.Translate( 0, -8 );
            g_UiMgr->SetScreenHighlight( Pos );

            // activate text
            m_pLoreLine1    ->SetFlag(ui_win::WF_VISIBLE, TRUE);
            m_pLoreLine2    ->SetFlag(ui_win::WF_VISIBLE, TRUE);
            m_pLoreLine3    ->SetFlag(ui_win::WF_VISIBLE, TRUE);
        }
    }
    else
    {
        // update any icon scaling
        UpdateIconScaling( DeltaTime );
    }

    // update the glow bar
    g_UiMgr->UpdateGlowBar(DeltaTime);

    // update everything else
    ui_dialog::OnUpdate( pWin, DeltaTime );

    if( m_State == DIALOG_STATE_ACTIVE )
    {
        // update highlight
        if( m_pLoreSelect->IsFocused() )
        {
            highLight = 0;
            irect Pos = m_pLoreSelect->GetPosition();
            Pos.Translate( 0, -8 );
            g_UiMgr->SetScreenHighlight( Pos );
        }
        else
        {
            for( s32 i = 0; i < 5; i++ )
            {
                if( m_pLoreButton[i]->IsFocused() )
                {
                    highLight = i + 1;
                    m_pSelectedIcon = m_pLoreButton[i];
                    g_UiMgr->SetScreenHighlight( m_pLoreMain->GetPosition() );
                    break;
                }
            }
        }
    }

    if( highLight != -1 && highLight != m_CurrHL )
    {
        m_CurrHL = highLight;
        PopulateLoreDetails( highLight == 0 );
    }
}

//==============================================================================

void dlg_lore_menu::InitIconScaling ( xbool ScaleDown )
{
    // scaling up or down
    m_bScaleDown  = ScaleDown;

    // The preview bitmap sits two units inside its frame.
    irect IconFrame( 0, 0, m_pSelectedIcon->GetWidth(), m_pSelectedIcon->GetHeight() );
    m_pSelectedIcon->LocalToScreen( IconFrame );
    IconFrame.Inflate( 2, 2 );

    // store requested frame size
    if( m_bScaleDown )
    {
        m_PreviewAmount = 1.0f;
        m_RequestedPos = IconFrame;
        
        m_StartPos = m_DrawPos;

        RestoreBackgroundMovie();

        // turn off textbox (if any)
        m_pTextBox->SetFlag( ui_win::WF_VISIBLE, FALSE );
        m_pTextBox->SetFlag( ui_win::WF_DISABLED, TRUE );
        m_pTextBox->SetActive( FALSE );
        
        g_UiMgr->EnableScreenHighlight();

        // turn on lore details
        m_pLoreDetails ->SetFlag(ui_win::WF_VISIBLE, TRUE);
        m_pLoreLine1   ->SetFlag(ui_win::WF_VISIBLE, TRUE);
        m_pLoreLine2   ->SetFlag(ui_win::WF_VISIBLE, TRUE);
        m_pLoreLine3   ->SetFlag(ui_win::WF_VISIBLE, TRUE);

        for( s32 i = 0; i < 5; i++ )
        {
            m_pLoreButton[i]->SetFlag( ui_win::WF_DISABLED, FALSE );
        }
    }
    else
    {
        m_PreviewAmount = 0.0f;

        // center the preview above the description in dialog coordinates
        const s32 PreviewWidth  = 244;
        const s32 PreviewHeight = 213;
        const s32 PreviewGap    = 6;

        const irect& Description = m_pTextBox->GetPosition();
        const s32    Left        = Description.l + (Description.GetWidth() - PreviewWidth) / 2;
        const s32    Top         = Description.t - PreviewGap - PreviewHeight;

        m_RequestedPos.Set( Left, Top, Left + PreviewWidth, Top + PreviewHeight );
        LocalToScreen( m_RequestedPos );

        m_StartPos = IconFrame;
        m_DrawPos = m_StartPos;
        m_pSelectedIcon->SetFlag( ui_win::WF_VISIBLE, FALSE );

        for( s32 i = 0; i < 5; i++ )
        {
            m_pLoreButton[i]->SetFlag( ui_win::WF_DISABLED, TRUE );
        }

        // disable vault selector while file is expanded
        m_pLoreSelect->SetFlag( ui_win::WF_DISABLED, TRUE );

        // disable the highlight
        g_UiMgr->DisableScreenHighlight();

        // load the selected still
        if( (m_CurrentType == LORE_TYPE_STILL) || (m_CurrentType == LORE_TYPE_TEXT) )
        {
            g_UiMgr->UnloadBitmap( "Still" );
            if( m_NumItems > 1 )
            {
                m_StillBitmapID = g_UiMgr->LoadBitmap( "Still", xfs( "LORE/GALLERY/%s%d.xbmp", m_FileName, m_CurrItem+1 ) );
            }
            else
            {
                m_StillBitmapID = g_UiMgr->LoadBitmap( "Still", xfs( "LORE/IMAGES/%s.xbmp", m_FileName ) );
            }
        }
    }

    
    // set up scaling
    m_scaleCount = 0.3f; // time to scale in seconds
    m_scaleAngle = 180.0f / m_scaleCount;

    // turn screen on
    m_bScreenIsOn = TRUE;

    // play scaling sound
    if( m_RequestedPos.b > m_StartPos.b )
    {
        g_AudioMgr.Play( "ResizeLarge" ); 
    }
    else
    {
        g_AudioMgr.Play( "ResizeSmall" );
    }
}

//==============================================================================

xbool dlg_lore_menu::UpdateIconScaling( f32 DeltaTime )
{
    // scale window if necessary
    if (m_scaleCount)
    {
        // apply delta time
        m_scaleCount -= DeltaTime;

        if (m_scaleCount <= 0)
        {
            // last one - make sure window is correct size
            m_scaleCount = 0;
            m_DrawPos = m_RequestedPos;

            if( m_bScaleDown )
            {
                m_PreviewAmount = 0.0f;
                m_bScreenIsOn = FALSE;
                m_State = DIALOG_STATE_ACTIVE;
                m_pSelectedIcon->SetFlag( ui_win::WF_VISIBLE, TRUE );
                GotoControl( m_pSelectedIcon );
                xwstring navText( g_StringTableMgr( "ui", "IDS_NAV_SELECT" ) );
                navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
                SetNavText( navText );

                // re-enable vault selector
                m_pLoreSelect->SetFlag( ui_win::WF_DISABLED, FALSE );
            }
            else
            {
                m_PreviewAmount = 1.0f;

                // what type of lore item do we have
                switch( m_CurrentType )
                {
                    case LORE_TYPE_VIDEO:
                    case LORE_TYPE_AUDIO:
                    {
                        const char* pAction = (m_CurrentType == LORE_TYPE_VIDEO) ? "IDS_NAV_PLAY_MOVIE" : "IDS_NAV_SELECT";
                        xwstring navText( g_StringTableMgr( "ui", pAction ) );
                        navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
                        SetNavText( navText );
                        m_pManager->SetFocusWindow( m_UserID, this );
                    }
                    break;

                    case LORE_TYPE_STILL:
                    case LORE_TYPE_TEXT:
                    {
                        // turn off lore details
                        m_pLoreDetails ->SetFlag(ui_win::WF_VISIBLE, FALSE);
                        m_pLoreLine1   ->SetFlag(ui_win::WF_VISIBLE, FALSE);
                        m_pLoreLine2   ->SetFlag(ui_win::WF_VISIBLE, FALSE);
                        m_pLoreLine3   ->SetFlag(ui_win::WF_VISIBLE, FALSE);

                        // make text box visible and fill with text
                        m_pTextBox->SetFlag( ui_win::WF_VISIBLE, TRUE );
                        m_pTextBox->SetFlag( ui_win::WF_DISABLED, FALSE );
                        m_pTextBox->SetActive( TRUE );
                        if( m_NumItems > 1 )
                        {
                            m_pTextBox->SetLabel( g_StringTableMgr( "lore", xfs( "%s_%d", m_FullDesc, m_CurrItem+1 ) ) );
                        }
                        else
                        {
                            m_pTextBox->SetLabel( g_StringTableMgr( "lore", m_FullDesc ) );
                        }
                        GotoControl( m_pTextBox );
                    }
                    break;
                }
            }
        }
        else
        {
            f32 const ScaleCurve = x_cos( DEG_TO_RAD( m_scaleAngle * m_scaleCount ) );

            f32 const Progress = 0.5f * (1.0f + ScaleCurve);
            m_DrawPos.l = static_cast<s32>( x_round( m_StartPos.l + (m_RequestedPos.l - m_StartPos.l) * Progress, 1.0f ) );
            m_DrawPos.t = static_cast<s32>( x_round( m_StartPos.t + (m_RequestedPos.t - m_StartPos.t) * Progress, 1.0f ) );
            m_DrawPos.r = static_cast<s32>( x_round( m_StartPos.r + (m_RequestedPos.r - m_StartPos.r) * Progress, 1.0f ) );
            m_DrawPos.b = static_cast<s32>( x_round( m_StartPos.b + (m_RequestedPos.b - m_StartPos.b) * Progress, 1.0f ) );
            m_PreviewAmount = m_bScaleDown ? 1.0f - Progress : Progress;

            // still more to do!
            return TRUE;
        }
    }

    // we're done!
    return FALSE;
}

//==============================================================================

void dlg_lore_menu::RestoreBackgroundMovie( void )
{
    if( m_bBackgroundMovieSuspended )
    {
        Movie.Close();
        g_StateMgr.EnableBackgroundMovie();
        m_bBackgroundMovieSuspended = FALSE;
    }
}

//==============================================================================

void dlg_lore_menu::PopulateLoreDetails( xbool bVaultDetails )
{
    if( m_pLoreSelect->GetSelection() == -1 )
    {
        return;
    }

    if( bVaultDetails )
    {
        player_profile& Profile = g_StateMgr.GetActiveProfile( 0 );
        const lore_vault* pVault = reinterpret_cast<const lore_vault*>( m_pLoreSelect->GetSelectedItemData() );
        m_VaultIndex = static_cast<s32>( m_pLoreSelect->GetSelectedItemData( 1 ) );

        u32 Count = 0;
        for( s32 i=0; i<NUM_PER_VAULT; i++ )
        {
#if defined (mbillington) || (jhowa) || (shird)
            if( 1 )
#else
            if( Profile.GetLoreAcquired( m_VaultIndex, i ) )
#endif
            {
                // set the bitmap based on the lore type            
                m_pLoreButton[i]->SetBitmap( m_LoreIconID[ g_LoreList.GetType( pVault->LoreID[i] ) ] );
                m_pLoreButton[i]->SetData( pVault->LoreID[i] );
                Count++;
            }
            else
            {
                m_pLoreButton[i]->SetBitmap( m_LoreIconID[LORE_TYPE_UNKNOWN] );
                m_pLoreButton[i]->SetData( pVault->LoreID[i] );
            }
        }

        m_pLoreLine1->SetLabel( m_pLoreSelect->GetSelectedItemLabel() );

        xwstring LevelCount( g_StringTableMgr( "ui", "IDS_LEVEL" ) );
        LevelCount += xwstring( "   : " );
        LevelCount += xwstring( xfs( "%d/%d", Count, NUM_PER_VAULT ) );
        m_pLoreLine2->SetLabel( LevelCount );

        xwstring OverallCount( g_StringTableMgr( "ui", "IDS_OVERALL" ) );
        OverallCount += xwstring( " : " );
        OverallCount += xwstring( xfs( "%d/90", Profile.GetTotalLoreAcquired() ) );
        m_pLoreLine3->SetLabel( OverallCount );

        xwstring navText;
        if( m_pLoreSelect->GetItemCount() > 1 )
        {
            navText += g_StringTableMgr( "ui", "IDS_NAV_CYCLE_VAULT" );
        }
        navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
        SetNavText( navText );
    }
    else
    {
        // get the lore info
        const lore_entry* pLoreEntry = g_LoreList.Find( m_pSelectedIcon->GetData() );
        const xwchar* pLoreText;

        if( !pLoreEntry )
        {
            pLoreText = g_StringTableMgr( "ui", "IDS_NULL" );
        }
#if defined (mbillington) || (jhowa) || (shird)
        else
        {
            pLoreText = g_StringTableMgr( "lore", pLoreEntry->ShortDesc );
        }
#else
        else if( g_StateMgr.GetActiveProfile( 0 ).GetLoreAcquired( m_VaultIndex, m_CurrHL-1 ) )
        {
            pLoreText = g_StringTableMgr( "lore", pLoreEntry->ShortDesc );
        }
        else
        {
            pLoreText = g_StringTableMgr( "lore", pLoreEntry->Clue );
        }
#endif

        ui_font* pFont      = g_UiMgr->GetFont( "small" );
        xwstring Wrapped;
        pFont->TextWrap( pLoreText, m_pLoreLine1->GetPosition(), Wrapped );
        m_pLoreLine1->SetLabel( Wrapped );
        m_pLoreLine2->SetLabel( g_StringTableMgr( "ui", "IDS_NULL" ) );
        m_pLoreLine3->SetLabel( g_StringTableMgr( "ui", "IDS_NULL" ) );

        xwstring navText(g_StringTableMgr( "ui", "IDS_NAV_SELECT" ));
        navText += g_StringTableMgr( "ui", "IDS_NAV_BACK" );
        SetNavText( navText );
    }
}

//==============================================================================
