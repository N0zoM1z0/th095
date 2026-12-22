#include "AnmManager.hpp"
#include "TextRenderer.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

namespace th095
{

void AnmManager::DrawTextInner(
    IDirect3DTexture8 *texture, i32 x, i32 y, i32 width, i32 height,
    i32 glyphWidth, i32 glyphHeight, COLORREF textColor,
    COLORREF shadowColor, const char *text, f32 scaleX, f32 scaleY)
{
    if (glyphWidth <= 0)
    {
        glyphWidth = 15;
    }
    if (glyphHeight <= 0)
    {
        glyphHeight = 15;
    }

    if (glyphWidth > 8)
    {
        TextRenderer::RenderTextToTextureBold(
            x, y, width, height, glyphWidth * scaleX, glyphHeight * scaleY,
            textColor, shadowColor, text, texture);
    }
}

#pragma var_order(textBuffer, glyphWidth)
void AnmManager::DrawTextLeft(AnmVm *vm, COLORREF textColor,
                                     COLORREF shadowColor,
                                     const char *format, ...)
{
    char textBuffer[128];
    i32 glyphWidth;
    va_list args;

    glyphWidth = vm->glyphWidth;
    va_start(args, format);
    vsprintf(textBuffer, format, args);
    va_end(args);

    this->DrawTextInner(
        vm->loadedSprite->texture,
        vm->loadedSprite->startPixelInclusive.x,
        vm->loadedSprite->startPixelInclusive.y,
        vm->loadedSprite->width,
        vm->loadedSprite->height,
        glyphWidth,
        vm->glyphHeight,
        textColor,
        shadowColor,
        textBuffer,
        vm->loadedSprite->scaleFactor.x,
        vm->loadedSprite->scaleFactor.y);

    vm->visible = 1;
}

#pragma var_order(textBuffer, glyphWidth)
void AnmManager::DrawTextRight(AnmVm *vm,
                                       COLORREF textColor,
                                       COLORREF shadowColor,
                                       const char *format, ...)
{
    char textBuffer[128];
    i32 x;
    i32 glyphWidth;
    va_list args;

    glyphWidth = vm->glyphWidth <= 0 ? 15 : vm->glyphWidth;
    va_start(args, format);
    vsprintf(textBuffer, format, args);
    va_end(args);

    x = vm->loadedSprite->startPixelInclusive.x +
        vm->loadedSprite->widthPx * vm->loadedSprite->scaleFactor.x -
        (f32)strlen(textBuffer) * glyphWidth *
            vm->loadedSprite->scaleFactor.x / 2.0f;
    this->DrawTextInner(
        vm->loadedSprite->texture, x,
        vm->loadedSprite->startPixelInclusive.y,
        vm->loadedSprite->width, vm->loadedSprite->height,
        glyphWidth, vm->glyphHeight, textColor, shadowColor, textBuffer,
        vm->loadedSprite->scaleFactor.x,
        vm->loadedSprite->scaleFactor.y);

    vm->visible = 1;
}

#pragma var_order(textBuffer, glyphWidth)
void AnmManager::DrawTextCentered(AnmVm *vm,
                                          COLORREF textColor,
                                          COLORREF shadowColor,
                                          const char *format, ...)
{
    char textBuffer[72];
    i32 x;
    i32 glyphWidth;
    va_list args;

    glyphWidth = vm->glyphWidth <= 0 ? 15 : vm->glyphWidth;
    va_start(args, format);
    vsprintf(textBuffer, format, args);
    va_end(args);

    x = vm->loadedSprite->startPixelInclusive.x +
        vm->loadedSprite->widthPx * vm->loadedSprite->scaleFactor.x / 2.0f -
        (f32)strlen(textBuffer) * glyphWidth *
            vm->loadedSprite->scaleFactor.x / 4.0f;
    this->DrawTextInner(
        vm->loadedSprite->texture, x,
        vm->loadedSprite->startPixelInclusive.y,
        vm->loadedSprite->width, vm->loadedSprite->height,
        glyphWidth, vm->glyphHeight, textColor, shadowColor, textBuffer,
        vm->loadedSprite->scaleFactor.x,
        vm->loadedSprite->scaleFactor.y);

    vm->visible = 1;
}

} // namespace th095
