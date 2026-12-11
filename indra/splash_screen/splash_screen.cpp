/**
 * @file splash_screen.cpp
 * @brief The viewer's logo, shown by the start script until the viewer's window is up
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

// Loading the viewer takes a few seconds before it can open a window of its own, and nothing showed that
// it had started. The start script (linux_tools/wrapper.sh) runs this first:
//
//   splash-screen <image.png>
//
// It shows the image centred on the screen, borderless, on a transparent background, until the viewer
// closes it (SIGTERM, once its window is up), it is clicked, the start script ends (the viewer quit or
// crashed first), or a minute has passed. Any failure just means no splash screen.

#include <SDL3/SDL.h>
#include <png.h>

#include <algorithm>
#include <cstdint>
#include <vector>

#include <unistd.h>

namespace
{
    constexpr int MAX_SIZE = 512;            // pixels across, at most
    constexpr float MAX_SCREEN_SHARE = 0.4f; // of the screen's height
    constexpr Uint64 MAX_SHOWN_MS = 60000;

    // RGBA with alpha multiplied in, as compositors blend transparent windows
    bool load_image(const char* file_name, std::vector<uint8_t>& pixels, int& width, int& height)
    {
        png_image image{};
        image.version = PNG_IMAGE_VERSION;
        if (!png_image_begin_read_from_file(&image, file_name))
        {
            return false;
        }
        image.format = PNG_FORMAT_RGBA;
        pixels.resize(PNG_IMAGE_SIZE(image));
        if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr))
        {
            png_image_free(&image);
            return false;
        }
        width = (int)image.width;
        height = (int)image.height;
        for (size_t i = 0; i < pixels.size(); i += 4)
        {
            const unsigned alpha = pixels[i + 3];
            for (size_t c = 0; c < 3; ++c)
            {
                pixels[i + c] = (uint8_t)((pixels[i + c] * alpha + 127) / 255);
            }
        }
        return true;
    }
}

int main(int argc, char** argv)
{
    if (argc < 2)
    {
        return 1;
    }
    const pid_t parent = getppid();

    std::vector<uint8_t> pixels;
    int image_width = 0;
    int image_height = 0;
    if (!load_image(argv[1], pixels, image_width, image_height) || image_width <= 0 || image_height <= 0)
    {
        return 1;
    }

    // X11 first, as the viewer itself: under Wayland a program can't place its own window. And a window the
    // window manager leaves alone (override-redirect, like a tooltip): COSMIC placed even an X11 window where
    // it liked, on another screen and off centre. SDL_VIDEODRIVER, when set, still decides.
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "x11,wayland");
    SDL_SetHint(SDL_HINT_X11_FORCE_OVERRIDE_REDIRECT, "1");
    if (!SDL_Init(SDL_INIT_VIDEO)) // SIGTERM and SIGINT arrive as SDL_EVENT_QUIT
    {
        return 1;
    }
    // The screen the mouse is on, where the launcher was just clicked; else the primary one
    float mouse_x = 0.f;
    float mouse_y = 0.f;
    SDL_GetGlobalMouseState(&mouse_x, &mouse_y);
    const SDL_Point mouse{ (int)mouse_x, (int)mouse_y };
    SDL_DisplayID display = SDL_GetDisplayForPoint(&mouse);
    if (!display)
    {
        display = SDL_GetPrimaryDisplay();
    }
    const SDL_DisplayMode* mode = display ? SDL_GetDesktopDisplayMode(display) : nullptr;
    int size = std::min(MAX_SIZE, std::max(image_width, image_height));
    if (mode && mode->h > 0)
    {
        size = std::min(size, (int)(mode->h * MAX_SCREEN_SHARE));
    }
    const int width = std::max(1, size * image_width / std::max(image_width, image_height));
    const int height = std::max(1, size * image_height / std::max(image_width, image_height));

    SDL_Window* window = SDL_CreateWindow("Splash", width, height,
                                          SDL_WINDOW_BORDERLESS | SDL_WINDOW_TRANSPARENT | SDL_WINDOW_UTILITY
                                              | SDL_WINDOW_NOT_FOCUSABLE | SDL_WINDOW_HIDDEN);
    SDL_Renderer* renderer = window ? SDL_CreateRenderer(window, nullptr) : nullptr;
    SDL_Texture* texture = renderer ? SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                                        image_width, image_height)
                                    : nullptr;
    if (!texture || !SDL_UpdateTexture(texture, nullptr, pixels.data(), image_width * 4))
    {
        SDL_Quit();
        return 1;
    }
    pixels.clear();
    pixels.shrink_to_fit();
    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND_PREMULTIPLIED);
    SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR);
    // Centred on the whole screen, panels included; placed again once shown, in case the window manager moved it
    SDL_Rect bounds{};
    const bool have_bounds = display && SDL_GetDisplayBounds(display, &bounds);
    auto place = [&]()
    {
        if (have_bounds)
        {
            SDL_SetWindowPosition(window, bounds.x + (bounds.w - width) / 2, bounds.y + (bounds.h - height) / 2);
        }
        else
        {
            SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
        }
    };
    place();

    auto draw = [&]()
    {
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 0);
        SDL_RenderClear(renderer);
        SDL_RenderTexture(renderer, texture, nullptr, nullptr);
        SDL_RenderPresent(renderer);
    };
    draw();
    SDL_ShowWindow(window);
    place();
    SDL_SyncWindow(window);
    draw();

    const Uint64 shown = SDL_GetTicks();
    bool done = false;
    while (!done)
    {
        SDL_Event event;
        if (SDL_WaitEventTimeout(&event, 200))
        {
            switch (event.type)
            {
            case SDL_EVENT_QUIT:
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                done = true;
                break;
            case SDL_EVENT_WINDOW_EXPOSED:
                draw();
                break;
            default:
                break;
            }
        }
        // The start script has ended (the viewer quit before closing this), or it is shown long enough
        done = done || getppid() != parent || SDL_GetTicks() - shown > MAX_SHOWN_MS;
    }

    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
