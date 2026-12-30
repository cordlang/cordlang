#include "application/lsp/lsp_internal.h"
#include "application/lsp/lsp_service.h"
#include "application/compiler/check_service.h"
#include "application/compiler/fmt_service.h"
#include "application/ports/fs_port.h"
#include "domain/meta/version.h"
#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#else
#include <unistd.h>
#endif

int g_shutdown = 0;
static void dispatch_message(const char *msg, const char *id) {
  const char *method = json_method(msg);
  int has_id = id != NULL;
  if (!method) return;

  if (g_shutdown && strcmp(method, "exit") != 0) {
    if (has_id) respond_err(id, -32600, "server has shut down");
    return;
  }
  if (strcmp(method, "initialize") == 0) {
    char caps[512];
    snprintf(caps, sizeof(caps),
             "{\"capabilities\":{"
             "\"textDocumentSync\":{\"openClose\":true,\"change\":1,\"save\":true},"
             "\"documentSymbolProvider\":true,"
             "\"definitionProvider\":true,"
             "\"referencesProvider\":true,"
             "\"renameProvider\":{\"prepareProvider\":true},"
             "\"completionProvider\":{\"triggerCharacters\":[\" \",\"=\",\"@\"]},"
             "\"hoverProvider\":true,"
             "\"codeActionProvider\":true,"
             "\"documentFormattingProvider\":true"
             "},\"serverInfo\":{\"name\":\"cordlang\",\"version\":\"%s\"}}",
             CORDLANG_VERSION);
    if (has_id) respond_ok(id, caps);
    return;
  }
  if (strcmp(method, "initialized") == 0) return;
  if (strcmp(method, "shutdown") == 0) {
    g_shutdown = 1;
    docs_free();
    if (has_id) respond_ok(id, "null");
    return;
  }
  if (strcmp(method, "exit") == 0) {
    compiler_session_enable(0);
    exit(g_shutdown ? 0 : 1);
  }
  if (strcmp(method, "textDocument/didOpen") == 0 ||
      strcmp(method, "textDocument/didChange") == 0 ||
      strcmp(method, "textDocument/didSave") == 0 ||
      strcmp(method, "textDocument/didClose") == 0) {
    char uri[1024];
    const char *td = json_params_member(msg, "textDocument");
    if (!td || !json_get_str(td, "uri", uri, sizeof(uri))) return;
    if (strcmp(method, "textDocument/didClose") == 0) {
      doc_close(uri);
      return;
    }
    char *text = NULL;
    if (strcmp(method, "textDocument/didOpen") == 0) {
      text = json_get_str_dup(td, "text");
    } else if (strcmp(method, "textDocument/didChange") == 0) {
      const char *changes = json_params_member(msg, "contentChanges");
      if (changes && *changes == '[') {
        changes++;
        while (isspace((unsigned char)*changes)) changes++;
        /* Full document synchronization; do not interpret range edits as text. */
        if (!json_object_find_value(changes, "range"))
          text = json_get_str_dup(changes, "text");
      }
    } else {
      text = json_get_str_dup(json_object_find_value(msg, "params"), "text");
    }
    LspDoc *d = NULL;
    if (text) {
      d = doc_upsert(uri, text);
    } else if (strcmp(method, "textDocument/didSave") == 0) {
      d = doc_find(uri);
      if (!d) d = doc_upsert(uri, NULL);
    }
    free(text);
    if (d) publish_diagnostics(uri, d);
    return;
  }
  if (strcmp(method, "textDocument/documentSymbol") == 0 && has_id) {
    handle_document_symbol(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/definition") == 0 && has_id) {
    handle_definition(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/references") == 0 && has_id) {
    handle_references(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/prepareRename") == 0 && has_id) {
    handle_prepare_rename(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/rename") == 0 && has_id) {
    handle_rename(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/completion") == 0 && has_id) {
    handle_completion(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/hover") == 0 && has_id) {
    handle_hover(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/codeAction") == 0 && has_id) {
    handle_code_action(id, msg);
    return;
  }
  if (strcmp(method, "textDocument/formatting") == 0 && has_id) {
    handle_formatting(id, msg);
    return;
  }
  if (has_id) respond_err(id, -32601, "method not found");
}

void handle_message(const char *msg) {
  char *id = json_id(msg);
  dispatch_message(msg, id);
  free(id);
}

static int discard_body(size_t len) {
  char buf[4096];
  while (len) {
    size_t n = len < sizeof(buf) ? len : sizeof(buf);
    if (fread(buf, 1, n, stdin) != n) return 0;
    len -= n;
  }
  return 1;
}

int lsp_service_run(void) {
#ifdef _WIN32
  /* LSP is a byte protocol. CRT text mode translates \n ↔ \r\n and
   * desyncs Content-Length against what editors / test harnesses send. */
  _setmode(_fileno(stdin), _O_BINARY);
  _setmode(_fileno(stdout), _O_BINARY);
#endif
  char *msg = malloc(MAX_MSG);
  if (!msg) return 1;
  compiler_session_enable(1);

  for (;;) {
    char header[256];
    size_t content_len = 0;
    /* Read headers */
    for (;;) {
      if (!fgets(header, sizeof(header), stdin)) {
        docs_free();
        compiler_session_enable(0);
        free(msg);
        return 0;
      }
      if (header[0] == '\r' || header[0] == '\n') break;
      const char *key = "content-length:";
      size_t i = 0;
      while (key[i] && tolower((unsigned char)header[i]) == key[i]) i++;
      if (!key[i]) {
        char *end;
        errno = 0;
        const char *p = header + i;
        while (isspace((unsigned char)*p)) p++;
        if (!isdigit((unsigned char)*p)) goto bad_frame;
        unsigned long v = strtoul(p, &end, 10);
        while (isspace((unsigned char)*end)) end++;
        if (errno || *end || (unsigned long)(size_t)v != v) goto bad_frame;
        content_len = (size_t)v;
      }
    }
    if (!content_len) goto bad_frame;
    if (content_len >= MAX_MSG) {
      if (!discard_body(content_len)) goto bad_frame;
      respond_err(NULL, -32700, "message too large");
      continue;
    }
    size_t got = fread(msg, 1, content_len, stdin);
    if (got != content_len) goto bad_frame;
    msg[content_len] = '\0';
    handle_message(msg);
  }
bad_frame:
  docs_free();
  compiler_session_enable(0);
  free(msg);
  return 1;
}
