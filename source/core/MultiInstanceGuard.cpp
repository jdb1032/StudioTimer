#include "MultiInstanceGuard.h"

#if defined(STUDIO_TIMER_WINDOWS)
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#endif

static constexpr const char* kMutexName = "Global\\StudioTimer_PrimaryInstance_v1";

MultiInstanceGuard::MultiInstanceGuard() = default;

MultiInstanceGuard::~MultiInstanceGuard()
{
    releasePrimary();
}

bool MultiInstanceGuard::tryBecomePrimary()
{
#if defined(STUDIO_TIMER_WINDOWS)
    // Create a named mutex.  If we created it (not just opened it), we are primary.
    m_mutex = CreateMutexA(nullptr, FALSE, kMutexName);
    if (m_mutex && GetLastError() != ERROR_ALREADY_EXISTS)
    {
        m_isPrimary = true;
        return true;
    }
    // Another instance holds the mutex — we are secondary.
    if (m_mutex) { CloseHandle(static_cast<HANDLE>(m_mutex)); m_mutex = nullptr; }
    m_isPrimary = false;
    return false;

#elif defined(STUDIO_TIMER_MACOS)
    // macOS: use a POSIX named semaphore as a lightweight IPC flag.
    // Placeholder – implement with sem_open(kMutexName, O_CREAT | O_EXCL, ...).
    m_isPrimary = true; // Always primary on macOS until IPC is implemented
    return true;

#else
    m_isPrimary = true;
    return true;
#endif
}

bool MultiInstanceGuard::isPrimary() const
{
    return m_isPrimary;
}

void MultiInstanceGuard::releasePrimary()
{
#if defined(STUDIO_TIMER_WINDOWS)
    if (m_mutex)
    {
        CloseHandle(static_cast<HANDLE>(m_mutex));
        m_mutex     = nullptr;
        m_isPrimary = false;
    }
#else
    m_isPrimary = false;
#endif
}

std::string MultiInstanceGuard::statusMessage() const
{
    return m_isPrimary
        ? "Primary instance"
        : "Secondary – not tracking (primary instance active in another track)";
}
