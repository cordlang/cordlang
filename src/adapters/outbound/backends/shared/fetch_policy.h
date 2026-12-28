#ifndef CORD_FETCH_POLICY_H
#define CORD_FETCH_POLICY_H
#include "domain/ir/ir.h"

/* Opt-in public JSON only. Reuse the browser's tab-local session storage.
 * Failed requests, malformed JSON and no-store responses are never saved. */
static inline int cord_fetch_policy(const IrNode *n) {
  return ir_attr(n, "cache") || ir_attr(n, "retries");
}

static inline const char *cord_fetch_loader(void) {
  return
    "(async (url, ttl, retries, signal) => {\n"
    "      const key = 'cord:json:1:' + new URL(url,location.href).href;\n"
    "      if (ttl) try {\n"
    "        const hit = JSON.parse(sessionStorage.getItem(key));\n"
    "        if (hit && Date.now() < Math.min(hit.until,hit.at+ttl*1000))\n"
    "          return Response.json(hit.data);\n"
    "      } catch {}\n"
    "      for (let n = 0; ; n++) {\n"
    "        let r;\n"
    "        try { r = await fetch(url, {signal}); } catch (e) {\n"
    "          if (signal?.aborted || n >= retries) throw e;\n"
    "        }\n"
    "        if (r?.ok && ttl && !/no-store|private/i.test(r.headers.get('cache-control')||'')) {\n"
    "          try {\n"
    "            const data = await r.clone().json(), at = Date.now();\n"
    "            sessionStorage.setItem(key, JSON.stringify({data,at,until:at+ttl*1000}));\n"
    "          } catch {}\n"
    "        }\n"
    "        if (r && (r.status < 500 || n >= retries)) return r;\n"
    "        await new Promise(resolve => setTimeout(resolve, 150 * 2**n));\n"
    "      }\n"
    "    })";
}
#endif
