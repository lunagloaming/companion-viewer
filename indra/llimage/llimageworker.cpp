/**
 * @file llimageworker.cpp
 * @brief Base class for images.
 *
 * $LicenseInfo:firstyear=2001&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "linden_common.h"

#include "llimageworker.h"
#include "llimagedxt.h"
#include "threadpool.h"
#include "fsimagebc7.h" // <FS:Luna Witch/>
#include <chrono> // <FS:Luna Witch/>

/*--------------------------------------------------------------------------*/
class ImageRequest
{
public:
    ImageRequest(const LLPointer<LLImageFormatted>& image,
                 S32 discard,
                 bool needs_aux,
                 const LLPointer<LLImageDecodeThread::Responder>& responder,
                 // <FS:Luna Witch> compress_bc7
                 //U32 request_id);
                 U32 request_id,
                 bool compress_bc7,
                 const FSBC7CacheHooks& bc7_cache);
                 // </FS:Luna Witch>
    virtual ~ImageRequest();

    /*virtual*/ bool processRequest();
    /*virtual*/ void finishRequest(bool completed);

private:
    // LLPointers stored in ImageRequest MUST be LLPointer instances rather
    // than references: we need to increment the refcount when storing these.
    // input
    LLPointer<LLImageFormatted> mFormattedImage;
    S32 mDiscardLevel;
    U32 mRequestId;
    bool mNeedsAux;
    bool mCompressBC7; // <FS:Luna Witch/>
    FSBC7CacheHooks mBC7Cache; // <FS:Luna Witch/>
    // output
    LLPointer<LLImageRaw> mDecodedImageRaw;
    LLPointer<LLImageRaw> mDecodedImageAux;
    bool mDecodedRaw;
    bool mDecodedAux;
    LLPointer<LLImageDecodeThread::Responder> mResponder;
    std::string mErrorString;};


//----------------------------------------------------------------------------

// MAIN THREAD
LLImageDecodeThread::LLImageDecodeThread(bool /*threaded*/)
    : mDecodeCount(0)
{
    mThreadPool = std::make_unique<LL::ThreadPool>("ImageDecode", 8);
    mThreadPool->start();
}

//virtual
LLImageDecodeThread::~LLImageDecodeThread()
{}

// MAIN THREAD
// virtual
size_t LLImageDecodeThread::update(F32 max_time_ms)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    return getPending();
}

size_t LLImageDecodeThread::getPending()
{
    return mThreadPool->getQueue().size();
}

LLImageDecodeThread::handle_t LLImageDecodeThread::decodeImage(
    const LLPointer<LLImageFormatted>& image,
    S32 discard,
    bool needs_aux,
    // <FS:Luna Witch> compress_bc7
    //const LLPointer<LLImageDecodeThread::Responder>& responder)
    const LLPointer<LLImageDecodeThread::Responder>& responder,
    bool compress_bc7,
    const FSBC7CacheHooks& bc7_cache)
    // </FS:Luna Witch>
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;

    U32 decode_id = ++mDecodeCount;
    if (decode_id == 0)
        decode_id = ++mDecodeCount;

    // Instantiate the ImageRequest right in the lambda, why not?
    bool posted = mThreadPool->getQueue().post(
        // <FS:Luna Witch> compress_bc7
        //[req = ImageRequest(image, discard, needs_aux, responder, decode_id)]
        [req = ImageRequest(image, discard, needs_aux, responder, decode_id, compress_bc7, bc7_cache)]
        // </FS:Luna Witch>
        () mutable
        {
            auto done = req.processRequest();
            req.finishRequest(done);
        });
    if (! posted)
    {
        LL_DEBUGS() << "Tried to start decoding on shutdown" << LL_ENDL;
        return 0;
    }

    return decode_id;
}

void LLImageDecodeThread::shutdown()
{
    mThreadPool->close();
}

LLImageDecodeThread::Responder::~Responder()
{
}

//----------------------------------------------------------------------------

ImageRequest::ImageRequest(const LLPointer<LLImageFormatted>& image,
                           S32 discard,
                           bool needs_aux,
                           const LLPointer<LLImageDecodeThread::Responder>& responder,
                           // <FS:Luna Witch> compress_bc7
                           //U32 request_id)
                           U32 request_id,
                           bool compress_bc7,
                           const FSBC7CacheHooks& bc7_cache)
                           // </FS:Luna Witch>
    : mFormattedImage(image),
      mDiscardLevel(discard),
      mNeedsAux(needs_aux),
      mCompressBC7(compress_bc7), // <FS:Luna Witch/>
      mBC7Cache(bc7_cache), // <FS:Luna Witch/>
      mDecodedRaw(false),
      mDecodedAux(false),
      mResponder(responder),
      mRequestId(request_id)
{
}

ImageRequest::~ImageRequest()
{
    mDecodedImageRaw = NULL;
    mDecodedImageAux = NULL;
    mFormattedImage = NULL;
}

//----------------------------------------------------------------------------


// Returns true when done, whether or not decode was successful.
bool ImageRequest::processRequest()
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;

    if (mFormattedImage.isNull())
        return true;

    const F32 decode_time_slice = 0.f; //disable time slicing
    bool done = true;

    LLImageDataLock lockFormatted(mFormattedImage);
    LLImageDataLock lockDecodedRaw(mDecodedImageRaw);
    LLImageDataLock lockDecodedAux(mDecodedImageAux);

    if (!mDecodedRaw)
    {
        // Decode primary channels
        if (mDecodedImageRaw.isNull())
        {
            // parse formatted header
            if (!mFormattedImage->updateData())
            {
                return true; // done (failed)
            }
            if ((mFormattedImage->getWidth() * mFormattedImage->getHeight() * mFormattedImage->getComponents()) == 0)
            {
                return true; // done (failed)
            }
            if (mDiscardLevel >= 0)
            {
                mFormattedImage->setDiscardLevel(mDiscardLevel);
            }
            // <FS:Luna Witch> The texture cache's BC7 copy, when it has one at this discard level, stands in for
            // decoding: BC7 decodes many times faster than JPEG 2000, and needs no compressing again afterwards.
            // Not for images that also need their alpha channel on its own (aux), which only J2C gives.
            if (mBC7Cache.load && mCompressBC7 && !mNeedsAux && mDiscardLevel >= 0
                && mFormattedImage->getCodec() == IMG_CODEC_J2C)
            {
                const auto decode_start = std::chrono::steady_clock::now();
                LLPointer<FSImageBC7> cached = mBC7Cache.load(mDiscardLevel);
                LLPointer<LLImageRaw> raw;
                // The size JPEG 2000 decoding gives at this discard level (power-of-two textures only, where
                // halving can't round differently)
                const U32 full_width = (U32)mFormattedImage->getWidth();
                const U32 full_height = (U32)mFormattedImage->getHeight();
                if (cached.notNull() && cached->getSourceComponents() == mFormattedImage->getComponents()
                    && (full_width & (full_width - 1)) == 0 && (full_height & (full_height - 1)) == 0
                    && cached->getWidth() == llmax(full_width >> mDiscardLevel, 1U)
                    && cached->getHeight() == llmax(full_height >> mDiscardLevel, 1U))
                {
                    raw = cached->decodeToRaw();
                }
                if (raw.notNull())
                {
                    FSImageBC7::addCacheHit((U64)std::chrono::duration_cast<std::chrono::microseconds>(
                        std::chrono::steady_clock::now() - decode_start).count());
                    raw->mBC7Cached = cached;
                    mDecodedImageRaw = raw;
                    mDecodedRaw = true;
                    mErrorString.clear();
                    return true; // done; no aux wanted
                }
            }
            // </FS:Luna Witch>
            mDecodedImageRaw = new LLImageRaw(mFormattedImage->getWidth(),
                                              mFormattedImage->getHeight(),
                                              mFormattedImage->getComponents());
        }

        // <FS:ND> Probably out of memory crash
        // done = mFormattedImage->decode(mDecodedImageRaw, decode_time_slice);
        // <FS:Luna Witch> timed, to compare with BC7 compression (fsimagebc7.h)
        //if( mDecodedImageRaw->getData() )
        //    done = mFormattedImage->decode(mDecodedImageRaw, decode_time_slice);
        if( mDecodedImageRaw->getData() )
        {
            const auto decode_start = std::chrono::steady_clock::now();
            done = mFormattedImage->decode(mDecodedImageRaw, decode_time_slice);
            FSImageBC7::addDecodeTime((U64)std::chrono::duration_cast<std::chrono::microseconds>(
                std::chrono::steady_clock::now() - decode_start).count());
        }
        // </FS:Luna Witch>
        else
        {
            LL_WARNS() << "No memory for LLImageRaw of size " << (U32)mFormattedImage->getWidth() << "x" << (U32)mFormattedImage->getHeight() << "x"
                       << (U32)mFormattedImage->getComponents() << LL_ENDL;
            done = false;
        }
        // </FS:ND>

        // some decoders are removing data when task is complete and there were errors
        mDecodedRaw = done && mDecodedImageRaw->getData();

        // <FS:Luna Witch> Compressed after it is shown, on FSBC7Compressor's threads, never here or on the main
        // thread: a copy, since the image itself may be changed once it is handed over. Only colour images:
        // FSImageBC7::compress() turns down luminance (1 or 2 components), so they aren't copied.
        // The copies count against their limit from here on (FSBC7Compressor::makeSource), not only once queued.
        // Not for a texture the cache knows BC7 harms at this discard level (it was tried before).
        if (mDecodedRaw && mCompressBC7 && mDecodedImageRaw->getComponents() >= 3
            && !(mBC7Cache.rejected && mDiscardLevel >= 0 && mBC7Cache.rejected(mDiscardLevel)))
        {
            std::function<void(const LLPointer<FSImageBC7>&)> store;
            if (mBC7Cache.store && mDiscardLevel >= 0)
            {
                store = [hook = mBC7Cache.store, discard = mDiscardLevel](const LLPointer<FSImageBC7>& bc7) { hook(discard, bc7); };
            }
            mDecodedImageRaw->mBC7Source = FSBC7Compressor::makeSource(mDecodedImageRaw, std::move(store));
        }
        // </FS:Luna Witch>

        // Pick up errors from decoding
        mErrorString = LLImage::getLastThreadError();
    }
    if (done && mNeedsAux && !mDecodedAux && mFormattedImage.notNull())
    {
        // Decode aux channel
        if (!mDecodedImageAux)
        {
            mDecodedImageAux = new LLImageRaw(mFormattedImage->getWidth(),
                                              mFormattedImage->getHeight(),
                                              1);
        }
        done = mFormattedImage->decodeChannels(mDecodedImageAux, decode_time_slice, 4, 4);
        mDecodedAux = done && mDecodedImageAux->getData();

        // Pick up errors from decoding
        mErrorString = LLImage::getLastThreadError();
    }

    return done;
}

void ImageRequest::finishRequest(bool completed)
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_TEXTURE;
    if (mResponder.notNull())
    {
        bool success = completed && mDecodedRaw && (!mNeedsAux || mDecodedAux);
        mResponder->completed(success, mErrorString, mDecodedImageRaw, mDecodedImageAux, mRequestId);
    }
    // Will automatically be deleted
}
