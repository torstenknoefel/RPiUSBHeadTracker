#include "WebGuard.h"
#include "WifiSetup.h"

#include <algorithm>
#include <cctype>

namespace web_guard
{
  std::string host_part(std::string host)
  {
    std::transform(host.begin(), host.end(), host.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    if (!host.empty() && host[0] == '[') {
      const auto end = host.find(']');
      return end == std::string::npos ? std::string() : host.substr(0, end + 1);
    }
    return host.substr(0, host.find(':'));
  }

  std::string url_host(const std::string& url)
  {
    const auto scheme = url.find("://");
    if (scheme == std::string::npos)
      return {};
    std::string authority = url.substr(scheme + 3);
    authority.erase(std::min(authority.find_first_of("/?#"), authority.size()));
    const auto at = authority.rfind('@');
    if (at != std::string::npos)
      authority.erase(0, at + 1);
    return host_part(authority);
  }

  Verdict check(bool changes, const std::string& host, const std::string& origin,
                const std::string& referer, const std::string& own_name)
  {
    if (!wifi::own_host_name(host, own_name))
      return Verdict::foreign_host;
    if (!changes)
      return Verdict::allowed;
    // The page that sent it: Origin, else Referer; neither: not from a browser
    const std::string& from = !origin.empty() ? origin : referer;
    if (from.empty())
      return Verdict::allowed;
    // The port is left out: after a port change the page may still come from the old one
    const std::string from_host = url_host(from);
    return !from_host.empty() && from_host == host_part(host) ? Verdict::allowed : Verdict::foreign_origin;
  }
}
