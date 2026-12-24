#pragma once

#include "diffbuild.hpp"
#include "inttypes.hpp"
#include "FileSystemApi.hpp"
#include <string.h>
#include <windows.h>

namespace th095
{

struct GameErrorContext
{
  public:
    GameErrorContext();
    ~GameErrorContext();

    void ResetContext()
    {
        this->bufferEnd = this->buffer;
        this->bufferEnd[0] = '\0';
    }

    void Flush();

    const char *Log(const char *fmt, ...);
    const char *Fatal(const char *fmt, ...);

  private:
    char buffer[0x2000];
    char *bufferEnd;
    i8 showMessageBox;
};

inline void GameErrorContext::Flush()
{
    if (this->bufferEnd != this->buffer)
    {
        Log("---------------------------------------------------------- \r\n");

        if (this->showMessageBox)
        {
            MessageBoxA(NULL, this->buffer, "log", MB_ICONSTOP);
        }

        FileSystem::WriteDataToFile("./log.txt", this->buffer, strlen(this->buffer));
    }
}

DIFFABLE_EXTERN(GameErrorContext, g_GameErrorContext);

} // namespace th095
