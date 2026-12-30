#include "adapters/outbound/parser/parser_internal.h"

void parser_parse_event_attr(Parser *p, Node *element) {
  parser_advance(p); /* @ */
  Token event = parser_peek(p);
  if (!parser_consume(p, TOKEN_IDENTIFIER, "Expected event name after @"))
    return;
  Node *evt_node = node_adopt(NODE_EVENT, parser_token_str(event), event.line, event.col);
  if (parser_consume(p, TOKEN_EQUALS, "Expected = after event name")) {
    Token handler = parser_peek(p);
    if (handler.type == TOKEN_LPAREN) {
      evt_node->value2 = parser_capture_call(p, 1);
    } else if (handler.type == TOKEN_IDENTIFIER) {
      parser_advance(p);
      if (parser_peek(p).type == TOKEN_LPAREN)
        evt_node->value2 = parser_capture_call(p, 0);
      else
        evt_node->value2 = parser_token_str(handler);
    } else {
      parser_fail(p, "Expected event handler expression", handler.line, handler.col);
    }
  }
  node_add_child(element, evt_node);
}
