#include "stdafx.h"

#include <PipeChannel.h>

using namespace weasel;
using namespace std;
using namespace boost;

#define _ThrowLastError throw ::GetLastError()
#define _ThrowCode(__c) throw __c
#define _ThrowIfNot(__c)                 \
  {                                      \
    DWORD err;                           \
    if ((err = ::GetLastError()) != __c) \
      throw err;                         \
  }

PipeChannelBase::PipeChannelBase(std::wstring&& pn_cmd,
                                 size_t bs = 4 * 1024,
                                 SECURITY_ATTRIBUTES* s = NULL)
    : pname(pn_cmd), buff_size(bs), sa(s) {};

PipeChannelBase::~PipeChannelBase() {
  // Thread-specific pointers are cleaned up automatically
}

bool PipeChannelBase::_Ensure() {
  try {
    HANDLE* phandle = _GetPipeHandle();
    if (_Invalid(*phandle)) {
      *phandle = _Connect(pname.c_str());
      return !_Invalid(*phandle);
    }
  } catch (...) {
    return false;
  }

  return true;
}

HANDLE PipeChannelBase::_Connect(const wchar_t* name) {
  HANDLE pipe = INVALID_HANDLE_VALUE;
  // Bound retries so a stalled or restarting server never freezes host UI.
  constexpr int kMaxWaitRetries = 4;
  int retries = 0;
  while (_Invalid(pipe = _TryConnect())) {
    if (++retries > kMaxWaitRetries) {
      _ThrowCode(static_cast<DWORD>(ERROR_SEM_TIMEOUT));
    }
    ::WaitNamedPipe(name, 250);
  }
  DWORD mode = PIPE_READMODE_MESSAGE;
  if (!SetNamedPipeHandleState(pipe, &mode, NULL, NULL)) {
    _ThrowLastError;
  }
  return pipe;
}

void PipeChannelBase::_Reconnect() {
  HANDLE* phandle = _GetPipeHandle();
  _FinalizePipe(*phandle);
  _Ensure();
}

HANDLE PipeChannelBase::_TryConnect() {
  auto pipe = ::CreateFile(pname.c_str(), GENERIC_READ | GENERIC_WRITE, 0, NULL,
                           OPEN_EXISTING, 0, NULL);
  if (!_Invalid(pipe)) {
    // connected to the pipe
    return pipe;
  }
  // being busy is not really an error since we just need to wait.
  _ThrowIfNot(ERROR_PIPE_BUSY);
  // All pipe instances are busy
  return INVALID_HANDLE_VALUE;
}

size_t PipeChannelBase::_WritePipe(HANDLE pipe, size_t s, char* b) {
  DWORD lwritten;
  if (!::WriteFile(pipe, b, static_cast<DWORD>(s), &lwritten, NULL) ||
      lwritten <= 0) {
    _ThrowLastError;
  }
  ::FlushFileBuffers(pipe);
  return lwritten;
}

size_t PipeChannelBase::_WritePipeNoFlush(HANDLE pipe, size_t s, char* b) {
  DWORD lwritten;
  if (!::WriteFile(pipe, b, static_cast<DWORD>(s), &lwritten, NULL) ||
      lwritten <= 0) {
    _ThrowLastError;
  }
  return lwritten;
}

void PipeChannelBase::_FinalizePipe(HANDLE& p) {
  if (!_Invalid(p)) {
    DisconnectNamedPipe(p);
    CloseHandle(p);
  }
  p = INVALID_HANDLE_VALUE;
}

void PipeChannelBase::_Receive(HANDLE pipe, LPVOID msg, size_t rec_len) {
  DWORD lread = 0;
  BOOL success =
      ::ReadFile(pipe, msg, static_cast<DWORD>(rec_len), &lread, NULL);
  if (!success) {
    _ThrowIfNot(ERROR_MORE_DATA);

    auto ctx = _GetContext();
    char* buf = ctx->buffer.get();
    lread = 0;
    success =
        ::ReadFile(pipe, buf, static_cast<DWORD>(buff_size), &lread, NULL);
    if (!success) {
      _ThrowLastError;
    }
    // Null-terminate just past the received payload instead of zeroing 64 KB.
    if (lread + sizeof(wchar_t) <= buff_size) {
      buf[lread] = 0;
      buf[lread + 1] = 0;
    } else if (buff_size >= sizeof(wchar_t)) {
      buf[buff_size - 2] = 0;
      buf[buff_size - 1] = 0;
    }
  }
  _GetContext()->has_body = false;
}

HANDLE PipeChannelBase::_ConnectServerPipe(std::wstring& pn) {
  HANDLE pipe =
      CreateNamedPipe(pn.c_str(), PIPE_ACCESS_DUPLEX,
                      PIPE_TYPE_MESSAGE | PIPE_READMODE_MESSAGE | PIPE_WAIT,
                      PIPE_UNLIMITED_INSTANCES, buff_size, buff_size, 0, sa);
  if (pipe == INVALID_HANDLE_VALUE) {
    _ThrowLastError;
  }
  if (!::ConnectNamedPipe(pipe, NULL) &&
      ::GetLastError() != ERROR_PIPE_CONNECTED) {
    DWORD err = ::GetLastError();
    _FinalizePipe(pipe);
    _ThrowCode(err);
  }
  return pipe;
}
