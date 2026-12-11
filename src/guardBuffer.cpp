#include "guardBuffer.h"

#include <QtGlobal>
#include <QByteArray>

#ifdef Q_OS_WIN
#include <windows.h>
#endif

#include <cstdint>

namespace {

bool readEnabled()
{
    const QByteArray value = qgetenv("EZCAP_GUARD_BUFFERS");
    return !value.isEmpty() && value != "0";
}

const bool g_enabled = readEnabled();

const size_t kPageSize = 4096;
const size_t kHeaderSize = 64;

} // namespace

bool guardBuffersEnabled()
{
    return g_enabled;
}

void *guardAlloc(size_t bytes)
{
    if(bytes == 0)
        bytes = 1;

    if(!g_enabled)
        return new unsigned char[bytes];

#ifdef Q_OS_WIN
    //数据块紧贴末尾，后面放开一个 PAGE_NOACCESS 的保护页
    const size_t total = ((bytes + kHeaderSize + kPageSize - 1) / kPageSize) * kPageSize;

    char *base = static_cast<char *>(VirtualAlloc(NULL, total + kPageSize,
                                                  MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if(base == NULL)
        return new unsigned char[bytes];

    DWORD oldProtect = 0;
    VirtualProtect(base + total, kPageSize, PAGE_NOACCESS, &oldProtect);

    char *data = base + total - bytes;
    data -= (reinterpret_cast<uintptr_t>(data) & 15);   //保持 16 字节对齐

    *reinterpret_cast<void **>(data - 16) = base;
    *reinterpret_cast<size_t *>(data - 8)  = total;

    return data;
#else
    return new unsigned char[bytes];
#endif
}

void guardFree(void *ptr)
{
    if(ptr == NULL)
        return;

    if(!g_enabled)
    {
        delete [] static_cast<unsigned char *>(ptr);
        return;
    }

#ifdef Q_OS_WIN
    char *data = static_cast<char *>(ptr);
    void *base = *reinterpret_cast<void **>(data - 16);
    if(base != NULL)
        VirtualFree(base, 0, MEM_RELEASE);
#endif
}
