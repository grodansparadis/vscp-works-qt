// canal_loopback_driver.cpp
//
// A minimal CANAL driver for the raw CAN regression test: every sent frame
// is received again. Built twice:
//
//   with LOOPBACK_FD    the CAN FD functions (CANAL 1.1) and the blocking
//                       receive are exported
//   without             only CanalOpen, CanalClose, CanalSend, CanalReceive
//                       and CanalDataAvailable, so the host has to poll
//
// The configuration string "fail" makes CanalOpen fail.
//

#include <canal.h>

#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>

#if defined(_WIN32)
// Exported by name with canal_loopback_std.def / canal_loopback_fd.def:
// canal.h declares the functions without __declspec(dllexport), and MSVC
// refuses a definition that adds it
#define LOOPBACK_EXPORT extern "C"
#define LOOPBACK_CALL __stdcall
#else
#define LOOPBACK_EXPORT extern "C" __attribute__((visibility("default")))
#define LOOPBACK_CALL
#endif

namespace {

std::mutex g_mutex;
std::condition_variable g_cv;
std::deque<canalMsgFD> g_queue;
bool g_open = false;

int
push(const canalMsgFD& msg)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (!g_open) {
    return CANAL_ERROR_NOT_OPEN;
  }
  g_queue.push_back(msg);
  g_cv.notify_all();
  return CANAL_ERROR_SUCCESS;
}

int
pop(canalMsgFD& msg)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  if (g_queue.empty()) {
    return CANAL_ERROR_FIFO_EMPTY;
  }
  msg = g_queue.front();
  g_queue.pop_front();
  return CANAL_ERROR_SUCCESS;
}

} // namespace

LOOPBACK_EXPORT long LOOPBACK_CALL
CanalOpen(const char* pDevice, unsigned long /*flags*/)
{
  if ((nullptr != pDevice) && (std::string("fail") == pDevice)) {
    return 0;
  }
  std::lock_guard<std::mutex> lock(g_mutex);
  g_queue.clear();
  g_open = true;
  return 1;
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalClose(long /*handle*/)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  g_open = false;
  g_queue.clear();
  g_cv.notify_all();
  return CANAL_ERROR_SUCCESS;
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalSend(long /*handle*/, const PCANALMSG pCanalMsg)
{
  if ((nullptr == pCanalMsg) || (pCanalMsg->sizeData > CANAL_MAX_DATA)) {
    return CANAL_ERROR_PARAMETER;
  }
  canalMsgFD msg;
  std::memset(&msg, 0, sizeof(msg));
  msg.flags    = static_cast<uint32_t>(pCanalMsg->flags);
  msg.id       = static_cast<uint32_t>(pCanalMsg->id);
  msg.sizeData = pCanalMsg->sizeData;
  std::memcpy(msg.data, pCanalMsg->data, pCanalMsg->sizeData);
  return push(msg);
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalReceive(long /*handle*/, PCANALMSG pCanalMsg)
{
  if (nullptr == pCanalMsg) {
    return CANAL_ERROR_PARAMETER;
  }
  canalMsgFD msg;
  const int rv = pop(msg);
  if (CANAL_ERROR_SUCCESS != rv) {
    return rv;
  }
  std::memset(pCanalMsg, 0, sizeof(*pCanalMsg));
  pCanalMsg->flags     = msg.flags;
  pCanalMsg->id        = msg.id;
  pCanalMsg->timestamp = 1234;
  pCanalMsg->sizeData  = (msg.sizeData > CANAL_MAX_DATA) ? CANAL_MAX_DATA : msg.sizeData;
  std::memcpy(pCanalMsg->data, msg.data, pCanalMsg->sizeData);
  return CANAL_ERROR_SUCCESS;
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalDataAvailable(long /*handle*/)
{
  std::lock_guard<std::mutex> lock(g_mutex);
  return static_cast<int>(g_queue.size());
}

LOOPBACK_EXPORT const char* LOOPBACK_CALL
CanalGetVendorString(void)
{
#ifdef LOOPBACK_FD
  return "VSCP Works loopback test driver (CAN FD)";
#else
  return "VSCP Works loopback test driver";
#endif
}

#ifdef LOOPBACK_FD

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalBlockingReceive(long handle, PCANALMSG pCanalMsg, unsigned long timeout)
{
  {
    std::unique_lock<std::mutex> lock(g_mutex);
    g_cv.wait_for(lock, std::chrono::milliseconds(timeout), [] { return !g_queue.empty() || !g_open; });
  }
  const int rv = CanalReceive(handle, pCanalMsg);
  return (CANAL_ERROR_FIFO_EMPTY == rv) ? CANAL_ERROR_TIMEOUT : rv;
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalSendFD(long /*handle*/, const PCANALMSGFD pCanalMsgFD)
{
  if ((nullptr == pCanalMsgFD) || (pCanalMsgFD->sizeData > CANAL_FD_MAX_DATA)) {
    return CANAL_ERROR_PARAMETER;
  }
  return push(*pCanalMsgFD);
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalReceiveFD(long /*handle*/, PCANALMSGFD pCanalMsgFD)
{
  if (nullptr == pCanalMsgFD) {
    return CANAL_ERROR_PARAMETER;
  }
  const int rv = pop(*pCanalMsgFD);
  if (CANAL_ERROR_SUCCESS == rv) {
    pCanalMsgFD->timestamp = 5678;
  }
  return rv;
}

LOOPBACK_EXPORT int LOOPBACK_CALL
CanalBlockingReceiveFD(long handle, PCANALMSGFD pCanalMsgFD, unsigned long timeout)
{
  {
    std::unique_lock<std::mutex> lock(g_mutex);
    g_cv.wait_for(lock, std::chrono::milliseconds(timeout), [] { return !g_queue.empty() || !g_open; });
  }
  const int rv = CanalReceiveFD(handle, pCanalMsgFD);
  return (CANAL_ERROR_FIFO_EMPTY == rv) ? CANAL_ERROR_TIMEOUT : rv;
}

#endif // LOOPBACK_FD
