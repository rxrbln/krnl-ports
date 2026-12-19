// SPDX-License-Identifier: GPL-3.0-or-later
// HTTP backend for offline SuperTuxKart builds.
#include "online/http_request.hpp"
#include "utils/log.hpp"
#include <cerrno>

namespace Online
{
bool globalHTTPRequestInit() { return false; }
void globalHTTPRequestCleanup() {}

void HTTPRequest::operation()
{
    m_result_code = ENETDOWN;
    setProgress(-1.0f);
    Log::error("HTTPRequest", "%s", getDownloadErrorMessage());
    Request::operation();
}

const char* HTTPRequest::getDownloadErrorMessage() const
{
    return "HTTP unavailable in the offline krnl build";
}
}
