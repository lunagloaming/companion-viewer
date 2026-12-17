/**
 * @file cvmissingassetplaceholder.cpp
 * @brief Missing texture and material placeholders: the texture's members and the grey material (see cvmissingasset.h).
 *
 * $LicenseInfo:firstyear=2026&license=viewerlgpl$
 * Phoenix Firestorm Viewer Source Code
 * Copyright (C) 2026 Luna Witch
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
 * The Phoenix Firestorm Project, Inc., 1831 Oakwood Drive, Fairmont, Minnesota 56031-3225 USA
 * http://www.firestormviewer.org
 * $/LicenseInfo$
 */

#include "llviewerprecompiledheaders.h"

#include "cvmissingasset.h"

#include "cvmissingassetlog.h"
#include "llappviewer.h"
#include "lldir.h"
#include "llfetchedgltfmaterial.h"
#include "llimagegl.h"
#include "llimagepng.h"
#include "lltexturefetch.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"

namespace
{
    // The placeholder image, read once. Null if the file is missing or unreadable.
    LLPointer<LLImageRaw> missing_texture_placeholder()
    {
        static LLPointer<LLImageRaw> image;
        static bool loaded = false;
        if (!loaded)
        {
            loaded = true;
            const std::string path = gDirUtilp->findSkinnedFilename("textures", "missing_texture_placeholder.png");
            LLPointer<LLImagePNG> png = new LLImagePNG();
            LLPointer<LLImageRaw> raw = new LLImageRaw();
            if (!path.empty() && png->load(path) && png->decode(raw, 0.f) && raw->getWidth() > 0
                && LLImageGL::checkSize(raw->getWidth(), raw->getHeight()))
            {
                image = raw;
            }
            else
            {
                LL_WARNS("Texture") << "Missing texture placeholder could not be read: '" << path << "'" << LL_ENDL;
            }
        }
        return image;
    }
}

bool LLViewerFetchedTexture::canUsePlaceholder() const
{
    static LLCachedControl<bool> enabled(gSavedSettings, "CVMissingTexturePlaceholder", true);
    // Map tiles are missing for every empty region, which is normal
    return enabled && !mUsesPlaceholder && !mPlaceholderUnusable && getFTType() != FTT_MAP_TILE;
}

bool LLViewerFetchedTexture::placeholderTakesMissing(bool is_missing, const std::string& reason)
{
    // No longer missing (a rebake or texture refresh): fetch the real texture again
    if (!is_missing && usesMissingTexturePlaceholder())
    {
        retryAfterPlaceholder();
        return true;
    }
    // Given up on: the placeholder instead of marking the texture missing
    if (!is_missing || mPlaceholderPending || !canUsePlaceholder())
    {
        return false;
    }
    CVMissingAssetLog::logTextureGivenUp(this, reason.empty() ? std::string("marked missing") : reason);
    if (mHasFetcher)
    {
        LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
        mHasFetcher = false;
        mIsFetching = false;
        mLastPacketTimer.reset();
        mFetchState = 0;
        mFetchPriority = 0;
    }
    mFetchRetryPending = false;
    mPlaceholderPending = true; // applied by the next updateFetch(), outside any texture creation in progress
    return true;
}

void LLViewerFetchedTexture::retryFailedFetchOnce()
{
    ++mFetchFailures;
    LL_WARNS("Texture") << mID << " fetch failed (" << mLastHttpGetStatus.toTerseString()
        << ", worker state " << mFetchState << "), trying once more" << LL_ENDL;
    if (mHasFetcher)
    {
        LLAppViewer::getTextureFetch()->deleteRequest(getID(), true);
        mHasFetcher = false;
    }
    mFetchRetryPending = true;
    mFetchRetryTimer.reset();
}

bool LLViewerFetchedTexture::showsPlaceholder()
{
    if (mPlaceholderPending)
    {
        applyMissingTexturePlaceholder();
        return true;
    }
    return mUsesPlaceholder; // until a rebake or texture refresh
}

bool LLViewerFetchedTexture::noImageTimedOut(F32 decode_priority)
{
    if (!canUsePlaceholder())
    {
        return false;
    }
    static LLCachedControl<F32> timeout(gSavedSettings, "CVMissingTextureTimeout", 240.f);
    const F64 now = LLFrameTimer::getTotalSeconds();
    const bool waiting = mIsFetching && decode_priority > 0.f && getDiscardLevel() < 0 && mRawImage.isNull();
    if (!mNoImageWait.update(now, waiting, timeout))
    {
        return false;
    }
    setIsMissingAsset(true, llformat("no image received after %.0f seconds (worker state %d)", mNoImageWait.waited(now), mFetchState));
    return true;
}

bool LLViewerFetchedTexture::fetchRetryWaiting() const
{
    return mFetchRetryPending && mFetchRetryTimer.getElapsedTimeF32() < CVMissingAsset::RETRY_DELAY;
}

void LLViewerFetchedTexture::resetMissingTexturePlaceholder()
{
    mUsesPlaceholder = false;
    mPlaceholderPending = false;
    mPlaceholderUnusable = false;
    mFetchFailures = 0;
    mFetchRetryPending = false;
}

void LLViewerFetchedTexture::applyMissingTexturePlaceholder()
{
    mPlaceholderPending = false;
    LLPointer<LLImageRaw> placeholder = missing_texture_placeholder();
    if (placeholder.isNull() || mGLTexturep.isNull())
    {
        mPlaceholderUnusable = true;
        setIsMissingAsset(true); // as without the placeholder
        return;
    }

    S8 components = placeholder->getComponents();
    if (mGLTexturep->getHasExplicitFormat() && mGLTexturep->getPrimaryFormat() == GL_RGBA)
    {
        components = 4; // the texture's format asks for an alpha channel: give it an opaque one
    }
    const U16 width = placeholder->getWidth();
    const U16 height = placeholder->getHeight();
    LLPointer<LLImageRaw> raw = new LLImageRaw(width, height, components);
    if (!raw->getData())
    {
        mPlaceholderUnusable = true;
        setIsMissingAsset(true);
        return;
    }
    CVMissingAsset::copyPixels(placeholder->getData(), placeholder->getComponents(), raw->getData(), components, width * height);

    destroyRawImage();
    mUsesPlaceholder = true;
    mIsMissingAsset = false;
    mRawImage = raw;
    sRawCount++;
    mRawDiscardLevel = 0;
    mFullWidth = width;
    mFullHeight = height;
    setTexelsPerImage();
    mIsRawImageValid = true;
    addToCreateTexture();
}

void LLViewerFetchedTexture::retryAfterPlaceholder()
{
    if (!usesMissingTexturePlaceholder())
    {
        return;
    }
    LL_INFOS("Texture") << mID << ": dropping the missing texture placeholder, fetching the texture again" << LL_ENDL;
    clearFetchedResults();
}

bool CVMissingAsset::materialGivenUp(const LLUUID& id, LLFetchedGLTFMaterial* material, const std::string& reason)
{
    static LLCachedControl<bool> enabled(gSavedSettings, "CVMissingMaterialPlaceholder", true);
    if (!enabled || !material)
    {
        return false;
    }
    // A plain matte grey: no textures, not metallic
    material->mTextureId.fill(LLUUID::null);
    material->mBaseColor = LLColor4(0.35f, 0.35f, 0.35f, 1.f); // linear; a mid grey on screen
    material->mEmissiveColor = LLColor3::black;
    material->mMetallicFactor = 0.f;
    material->mRoughnessFactor = 0.9f;
    material->mAlphaMode = LLGLTFMaterial::ALPHA_MODE_OPAQUE;
    material->mDoubleSided = false;
    CVMissingAssetLog::logMaterialGivenUp(id, material, reason);
    return true;
}
