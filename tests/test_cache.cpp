// SPDX-License-Identifier: GPL-3.0-only
// Additional permission under GPLv3 section 7: see LICENSE-EXCEPTION.
#include "../OpenAlphaReader/http_cache.h"
#include <cassert>
#include <cstdio>
using namespace oar;
int main(){
    assert(web_encoding("")==WebEncoding::Identity);
    assert(web_encoding("gzip, deflate, br, zstd")==WebEncoding::Gzip);
    assert(web_encoding(" GZIP ; q=0.8, br")==WebEncoding::Gzip);
    assert(web_encoding("gzip;q=0, *;q=1")==WebEncoding::Identity);
    assert(web_encoding("gzip;q=0, identity;q=0")==WebEncoding::NotAcceptable);
    assert(web_encoding("gzip;q=0.3, identity;q=0.9")==WebEncoding::Identity);
    assert(web_encoding("gzip;q=1.1")==WebEncoding::Identity);
    assert(web_encoding("*;q=0")==WebEncoding::NotAcceptable);
    assert(web_encoding("*")==WebEncoding::Gzip);
    assert(web_encoding("gzip;q=0.000")==WebEncoding::Identity);
    const char*tag="\"abc123\"";
    assert(etag_matches(tag,tag)&&etag_matches("W/\"abc123\"",tag));
    assert(etag_matches("\"a,b,c\", W/\"abc123\", \"def\"",tag));
    assert(etag_matches("*",tag));
    assert(!etag_matches("\"abc1234\"",tag));
    assert(!etag_matches("\"def\"",tag));
    assert(!etag_matches("",tag));
    assert(!etag_matches("\"abc123\"junk",tag));
    puts("PASS: HTTP content encoding negotiation, q=0/wildcard, weak/list ETag comparison");
}
