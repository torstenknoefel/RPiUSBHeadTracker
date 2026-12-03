#pragma once
#include <string>

// Keeps other web sites away from the tracker's web page, which has no login.
//
// A page from the internet, open in a browser on the same network, could
// otherwise send the tracker commands (forget the Wi-Fi, change settings,
// restart; "cross-site request forgery"), or reach it under a name of its own
// that points to the tracker's address and so read its answers, the camera
// picture too ("DNS rebinding"). Against that:
// - a request must use one of the tracker's own names or an IP address (Host),
// - a request that changes something must come from the tracker's own pages
//   (Origin, or Referer when a browser leaves Origin out).
// Requests without Origin and Referer (curl, scripts) are allowed: a browser
// always sends one of them with a request from another site.
namespace web_guard
{
  // Host part of a Host header, lowercase, without the port:
  // "Dacia:18080" -> "dacia", "[fe80::1]:18080" -> "[fe80::1]"
  std::string host_part(std::string host);

  // Host part of an Origin or Referer value, as host_part:
  // "http://dacia:18080/config" -> "dacia"; empty if it is no such address ("null")
  std::string url_host(const std::string& url);

  enum class Verdict
  {
    allowed,
    foreign_host,    // a name that is not the tracker's own
    foreign_origin,  // a change sent by a page of another site
  };

  // 'changes': the request may change something (not GET, HEAD or OPTIONS);
  // 'own_name': the tracker's host name
  Verdict check(bool changes, const std::string& host, const std::string& origin,
                const std::string& referer, const std::string& own_name);
}
