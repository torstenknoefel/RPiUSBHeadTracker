#include <gtest/gtest.h>

#include "WebGuard.h"

using web_guard::Verdict;
using web_guard::check;

TEST(WebGuard, HostPart)
{
  EXPECT_EQ(web_guard::host_part("Dacia:18080"), "dacia");
  EXPECT_EQ(web_guard::host_part("10.1.2.38"), "10.1.2.38");
  EXPECT_EQ(web_guard::host_part("[fe80::1]:18080"), "[fe80::1]");
  EXPECT_EQ(web_guard::host_part(""), "");
}

TEST(WebGuard, UrlHost)
{
  EXPECT_EQ(web_guard::url_host("http://dacia:18080"), "dacia");
  EXPECT_EQ(web_guard::url_host("http://Dacia.local:18080/config?x=1"), "dacia.local");
  EXPECT_EQ(web_guard::url_host("http://10.42.0.1/portal"), "10.42.0.1");
  EXPECT_EQ(web_guard::url_host("http://[fe80::1]:18080/"), "[fe80::1]");
  EXPECT_EQ(web_guard::url_host("http://user@dacia/"), "dacia");
  EXPECT_EQ(web_guard::url_host("null"), "");
  EXPECT_EQ(web_guard::url_host(""), "");
}

TEST(WebGuard, OwnPagesMayChangeThings)
{
  EXPECT_EQ(check(true, "dacia:18080", "http://dacia:18080", "", "dacia"), Verdict::allowed);
  EXPECT_EQ(check(true, "10.1.2.38:18080", "http://10.1.2.38:18080", "", "dacia"), Verdict::allowed);
  EXPECT_EQ(check(true, "Dacia.local:18080", "http://dacia.local:18080", "", "dacia"), Verdict::allowed);
  // hotspot: port 80 is passed on to the tracker's port
  EXPECT_EQ(check(true, "10.42.0.1", "http://10.42.0.1", "", "dacia"), Verdict::allowed);
  // after a port change the page may still come from the old port
  EXPECT_EQ(check(true, "dacia:8080", "http://dacia:18080", "", "dacia"), Verdict::allowed);
  // no Origin: the Referer counts
  EXPECT_EQ(check(true, "dacia:18080", "", "http://dacia:18080/config", "dacia"), Verdict::allowed);
  // neither: not a browser (curl, scripts)
  EXPECT_EQ(check(true, "dacia:18080", "", "", "dacia"), Verdict::allowed);
}

TEST(WebGuard, OtherSitesMayNotChangeThings)
{
  EXPECT_EQ(check(true, "dacia:18080", "https://evil.example", "", "dacia"), Verdict::foreign_origin);
  EXPECT_EQ(check(true, "10.1.2.38:18080", "http://10.1.2.99:8000", "", "dacia"), Verdict::foreign_origin);
  // same tracker, but under another of its names: also refused (only one counts per page)
  EXPECT_EQ(check(true, "10.1.2.38:18080", "http://dacia:18080", "", "dacia"), Verdict::foreign_origin);
  EXPECT_EQ(check(true, "dacia:18080", "null", "", "dacia"), Verdict::foreign_origin);
  EXPECT_EQ(check(true, "dacia:18080", "", "https://evil.example/page", "dacia"), Verdict::foreign_origin);
  // Origin wins over a Referer that looks right
  EXPECT_EQ(check(true, "dacia:18080", "https://evil.example", "http://dacia:18080/", "dacia"),
            Verdict::foreign_origin);
}

TEST(WebGuard, ReadingNeedsAnOwnName)
{
  EXPECT_EQ(check(false, "dacia:18080", "", "", "dacia"), Verdict::allowed);
  // a page of another site may load the picture, but cannot read it (no CORS)
  EXPECT_EQ(check(false, "dacia:18080", "https://evil.example", "", "dacia"), Verdict::allowed);
  // DNS rebinding: another site's name that points to the tracker
  EXPECT_EQ(check(false, "evil.example:18080", "", "", "dacia"), Verdict::foreign_host);
  EXPECT_EQ(check(true, "evil.example:18080", "http://evil.example:18080", "", "dacia"), Verdict::foreign_host);
  // a phone on the hotspot checking for internet
  EXPECT_EQ(check(false, "connectivitycheck.gstatic.com", "", "", "dacia"), Verdict::foreign_host);
}
