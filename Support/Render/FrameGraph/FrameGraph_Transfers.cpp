//=========================================================================
//
//  FrameGraph_Transfers.cpp
//
//=========================================================================

#include "FrameGraph_Private.hpp"

namespace render
{

//=========================================================================
//  TYPES
//=========================================================================

struct FrameGraphBuilder::TransferData
{
    //-------------------------------------------------------------------------
    //  FUNCTIONS
    //-------------------------------------------------------------------------

    TransferData( void ) = default;

    TransferData( TransferData&& Data ) noexcept
        : Resource( Data.Resource ),
          pBuffer( Data.pBuffer ),
          pTexture( Data.pTexture ),
          BufferUpload( Data.BufferUpload ),
          TextureUpload( Data.TextureUpload ),
          pBytes( Data.pBytes ),
          GenerateMips( Data.GenerateMips ),
          pPending( Data.pPending )
    {
        Data.pBytes = NULL;
    }

    ~TransferData( void )
    {
        if( pBytes )
        {
            x_free( pBytes );
        }
    }

    TransferData( const TransferData& Data )             = delete;
    TransferData& operator=( const TransferData& Data ) = delete;
    TransferData& operator=( TransferData&& Data )      = delete;

    //-------------------------------------------------------------------------
    //  DATA
    //-------------------------------------------------------------------------

    RenderResourceHandle      Resource;
    rbuffer*                  pBuffer = NULL;
    vram_texture*             pTexture = NULL;
    rbuffer_upload_desc       BufferUpload;
    vram_texture_upload_desc  TextureUpload;

    u8*                       pBytes = NULL;
    xbool                     GenerateMips = FALSE;
    xbool*                    pPending = NULL;
};

//-------------------------------------------------------------------------

struct FrameGraphBuilder::TransferBatchData
{
    enum
    {
        MAX_ITEMS = 64
    };

    struct Entry
    {
        RenderResourceHandle      Resource;
        rbuffer_upload_batch_item Item;
    };

    TransferBatchData( void ) = default;

    TransferBatchData( TransferBatchData&& Data ) noexcept
        : pEntries( Data.pEntries ),
          Count( Data.Count )
    {
        Data.pEntries = NULL;
        Data.Count    = 0;
    }

    ~TransferBatchData( void )
    {
        if( pEntries )
        {
            for( u32 i = 0; i < Count; ++i )
            {
                pEntries[i].~Entry();
            }
            x_free( pEntries );
        }
    }

    TransferBatchData( const TransferBatchData& Data )             = delete;
    TransferBatchData& operator=( const TransferBatchData& Data ) = delete;
    TransferBatchData& operator=( TransferBatchData&& Data )      = delete;

    Entry* pEntries = NULL;
    u32    Count    = 0;
};

//=========================================================================
//  IMPLEMENTATION
//=========================================================================

xbool FrameGraphBuilder::ExecuteTransferBatch( RenderPassContext& Context, const TransferBatchData& Data )
{
    rbuffer_upload_batch_item Items[TransferBatchData::MAX_ITEMS];
    for( u32 i = 0; i < Data.Count; ++i )
    {
        const TransferBatchData::Entry& Entry = Data.pEntries[i];
        const rbuffer* pBuffer = Context.GetFrame().pGraph->GetBuffer( Entry.Resource );
        if( !pBuffer || !Context.GetFrame().pGraph->GetShaderResource( Entry.Resource ) ||
            Entry.Item.pBuffer->pBackend != pBuffer->pBackend ||
            Entry.Item.pBuffer->Desc.Size != pBuffer->Desc.Size ||
            Entry.Item.pBuffer->Desc.Stride != pBuffer->Desc.Stride ||
            Entry.Item.pBuffer->Desc.UsageFlags != pBuffer->Desc.UsageFlags )
        {
            return FALSE;
        }
        Items[i] = Entry.Item;
    }
    return rbuffer_UploadBatch( Items, Data.Count );
}

//=========================================================================

xbool FrameGraphBuilder::ExecuteTransfer( RenderPassContext& Context, const TransferData& Data )
{
    if( !Context.GetFrame().pGraph->GetShaderResource( Data.Resource ) )
    {
        return FALSE;
    }

    if( Data.GenerateMips )
    {
        return vram_GenerateMipmaps( *Data.pTexture );
    }

    if( Data.pBuffer )
    {
        return rbuffer_Upload( *Data.pBuffer, Data.BufferUpload );
    }

    if( !vram_UploadTexture( *Data.pTexture, Data.TextureUpload ) )
    {
        return FALSE;
    }
    if( Data.pPending )
    {
        *Data.pPending = FALSE;
    }
    return TRUE;
}

//=========================================================================

xbool FrameGraphBuilder::QueueUpload( rbuffer& Buffer, const rbuffer_upload_desc& Upload )
{
    if( !CanDeclare( "QueueUpload" ) || !Buffer || !Upload.pData || !Upload.Size || Upload.Size > 0x7fffffffu ||
        Upload.Offset > Buffer.Desc.Size || Upload.Size > Buffer.Desc.Size - Upload.Offset )
    {
        Fail( "invalid buffer upload" );
        return FALSE;
    }

    TransferData Data;
    Data.Resource      = ImportExternal( Buffer, Buffer.Desc.pDebugName ? Buffer.Desc.pDebugName : "ExternalBuffer" );
    Data.pBuffer       = &Buffer;
    Data.BufferUpload  = Upload;
    Data.pBytes        = static_cast<u8*>( x_malloc( Upload.Size ) );
    if( !Data.pBytes )
    {
        Fail( "failed to allocate buffer upload staging storage" );
        return FALSE;
    }
    x_memcpy( Data.pBytes, Upload.pData, Upload.Size );
    Data.BufferUpload.pData = Data.pBytes;
    const RenderResourceHandle Resource = Data.Resource;

    RenderPassDesc Desc;
    Desc.pDebugName = "UploadBuffer";
    Desc.Type       = RENDER_PASS_TRANSFER;
    const RenderPassId Pass = AddPass( Desc, ExecuteTransfer, static_cast<TransferData&&>( Data ) );
    if( Pass == INVALID_RENDER_PASS || !Resource.IsValid() )
    {
        return FALSE;
    }

    AddWriteAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_COPY_DEST );
    if( !Upload.bCycle && ( Upload.Offset || Upload.Size != Buffer.Desc.Size ) )
    {
        AddReadAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_PRESERVE );
    }
    return TRUE;
}

//=========================================================================

xbool FrameGraphBuilder::QueueUpload( rbuffer& Buffer, const void* pData, u32 Size, u32 Offset, xbool Cycle )
{
    rbuffer_upload_desc Upload;
    Upload.pData = pData;
    Upload.Size = Size;
    Upload.Offset = Offset;
    Upload.bCycle = Cycle;
    return QueueUpload( Buffer, Upload );
}

//=========================================================================

xbool FrameGraphBuilder::QueueUploadBatch( const rbuffer_upload_batch_item* pItems, u32 Count )
{
    if( Count && !pItems )
    {
        Fail( "buffer upload batch has no items" );
        return FALSE;
    }
    xbool Batch = Count >= 2 && Count <= TransferBatchData::MAX_ITEMS;
    u32 TotalSize = 0;
    if( Batch )
    {
        TotalSize = static_cast<u32>( sizeof( TransferBatchData::Entry ) ) * Count;
        for( u32 i = 0; i < Count && Batch; ++i )
        {
            const rbuffer* pBuffer = pItems[i].pBuffer;
            const rbuffer_upload_desc& Upload = pItems[i].Upload;
            if( !pBuffer || !*pBuffer || !Upload.pData || !Upload.Size ||
                Upload.Size > 0x7fffffffu || Upload.Offset > pBuffer->Desc.Size ||
                Upload.Size > pBuffer->Desc.Size - Upload.Offset ||
                Upload.Size > 0x7fffffffu - TotalSize )
            {
                Batch = FALSE;
                break;
            }
            TotalSize += Upload.Size;
            for( u32 j = 0; j < i; ++j )
            {
                if( pItems[j].pBuffer->pBackend == pBuffer->pBackend )
                {
                    Batch = FALSE;
                    break;
                }
            }
        }
    }

    if( Batch )
    {
        if( !CanDeclare( "QueueUpload" ) )
        {
            Fail( "invalid buffer upload" );
            return FALSE;
        }

        TransferBatchData Data;
        Data.pEntries = static_cast<TransferBatchData::Entry*>( x_malloc( TotalSize ) );
        if( !Data.pEntries )
        {
            Fail( "failed to allocate buffer upload staging storage" );
            return FALSE;
        }
        u8* pBytes = reinterpret_cast<u8*>( Data.pEntries + Count );
        for( u32 i = 0; i < Count; ++i )
        {
            TransferBatchData::Entry& Entry = *new ( Data.pEntries + i ) TransferBatchData::Entry;
            ++Data.Count;
            Entry.Item = pItems[i];
            Entry.Resource = ImportExternal( *Entry.Item.pBuffer,
                Entry.Item.pBuffer->Desc.pDebugName ? Entry.Item.pBuffer->Desc.pDebugName : "ExternalBuffer" );
            if( !Entry.Resource.IsValid() )
            {
                return FALSE;
            }
            x_memcpy( pBytes, Entry.Item.Upload.pData, Entry.Item.Upload.Size );
            Entry.Item.Upload.pData = pBytes;
            pBytes += Entry.Item.Upload.Size;
        }

        const TransferBatchData::Entry* pEntries = Data.pEntries;
        RenderPassDesc Desc;
        Desc.pDebugName = "UploadBufferBatch";
        Desc.Type       = RENDER_PASS_TRANSFER;
        const RenderPassId Pass = AddPass( Desc, ExecuteTransferBatch, static_cast<TransferBatchData&&>( Data ) );
        if( Pass == INVALID_RENDER_PASS )
        {
            return FALSE;
        }
        for( u32 i = 0; i < Count; ++i )
        {
            const TransferBatchData::Entry& Entry = pEntries[i];
            AddWriteAccess( Pass, Entry.Resource, RENDER_RESOURCE_ACCESS_COPY_DEST );
            if( !Entry.Item.Upload.bCycle &&
                ( Entry.Item.Upload.Offset || Entry.Item.Upload.Size != Entry.Item.pBuffer->Desc.Size ) )
            {
                AddReadAccess( Pass, Entry.Resource, RENDER_RESOURCE_ACCESS_PRESERVE );
            }
        }
        return TRUE;
    }

    for( u32 i = 0; i < Count; ++i )
    {
        if( !pItems[i].pBuffer || !QueueUpload( *pItems[i].pBuffer, pItems[i].Upload ) )
        {
            return FALSE;
        }
    }
    return TRUE;
}

//=========================================================================

xbool FrameGraphBuilder::QueueUpload( vram_texture& Texture, const vram_texture_upload_desc& Upload, xbool* pPending )
{
    if( !CanDeclare( "QueueUpload" ) || !Texture || !Upload.pData || !Upload.Size || Upload.Size > 0x7fffffffu )
    {
        Fail( "invalid texture upload" );
        return FALSE;
    }

    if( pPending && m_PendingTextureUploads.Find( pPending ) >= 0 )
    {
        return TRUE;
    }

    TransferData Data;
    Data.Resource      = ImportExternal( Texture, Texture.Desc.pDebugName ? Texture.Desc.pDebugName : "ExternalTexture" );
    Data.pTexture      = &Texture;
    Data.pPending      = pPending;
    Data.TextureUpload = Upload;
    Data.pBytes        = static_cast<u8*>( x_malloc( Upload.Size ) );
    if( !Data.pBytes )
    {
        Fail( "failed to allocate texture upload staging storage" );
        return FALSE;
    }
    x_memcpy( Data.pBytes, Upload.pData, Upload.Size );
    Data.TextureUpload.pData = Data.pBytes;
    const RenderResourceHandle Resource = Data.Resource;

    RenderPassDesc Desc;
    Desc.pDebugName = "UploadTexture";
    Desc.Type       = RENDER_PASS_TRANSFER;
    const RenderPassId Pass = AddPass( Desc, ExecuteTransfer, static_cast<TransferData&&>( Data ) );
    if( Pass == INVALID_RENDER_PASS || !Resource.IsValid() )
    {
        return FALSE;
    }

    AddWriteAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_COPY_DEST );
    if( !Upload.bCycle )
    {
        AddReadAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_PRESERVE );
    }
    if( pPending )
    {
        m_PendingTextureUploads.Append() = pPending;
    }
    return TRUE;
}

//=========================================================================

xbool FrameGraphBuilder::QueueUploadBatch( const vram_texture_upload_batch_item* pItems, u32 Count,
                                          xbool* const* ppPending )
{
    if( Count && !pItems )
    {
        Fail( "texture upload batch has no items" );
        return FALSE;
    }
    for( u32 i = 0; i < Count; ++i )
    {
        if( !pItems[i].pTexture ||
            !QueueUpload( *pItems[i].pTexture, pItems[i].Upload, ppPending ? ppPending[i] : NULL ) )
        {
            return FALSE;
        }
    }
    return TRUE;
}

//=========================================================================

xbool FrameGraphBuilder::QueueGenerateMipmaps( vram_texture& Texture )
{
    if( !CanDeclare( "QueueGenerateMipmaps" ) || !Texture )
    {
        Fail( "invalid mip generation resource" );
        return FALSE;
    }
    if( Texture.Desc.MipCount <= 1 )
    {
        return TRUE;
    }

    TransferData Data;
    Data.Resource      = ImportExternal( Texture, Texture.Desc.pDebugName ? Texture.Desc.pDebugName : "MipTexture" );
    Data.pTexture      = &Texture;
    Data.GenerateMips  = TRUE;
    const RenderResourceHandle Resource = Data.Resource;

    RenderPassDesc Desc;
    Desc.pDebugName = "GenerateMipmaps";
    Desc.Type       = RENDER_PASS_TRANSFER;
    const RenderPassId Pass = AddPass( Desc, ExecuteTransfer, static_cast<TransferData&&>( Data ) );
    if( Pass == INVALID_RENDER_PASS || !Resource.IsValid() )
    {
        return FALSE;
    }

    AddReadAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_COPY_SOURCE | RENDER_RESOURCE_ACCESS_PRESERVE );
    AddWriteAccess( Pass, Resource, RENDER_RESOURCE_ACCESS_COPY_DEST );
    return TRUE;
}

//=========================================================================

} // namespace render
