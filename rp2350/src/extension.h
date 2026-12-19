// Language extension: DAC command (FreshJam DAC9-16).
//
// DAC is added through extension_parse()/extension_command() instead of
// the token table, so the 1.4.3 token numbers and saved LIST format are
// unchanged (no VERSION15 token shift).  The extension token code is a
// runtime-only value and is never stored in a program.
#ifndef __EXTENSION_H__
#define __EXTENSION_H__

#include "fresh_dac_parse.h"

#define TOKEN_FRESH_DAC 1000

void IJB_dac(int port, int value); // ichigojam-io.h

void extension_init() {}

int extension_parse() { // if match ret code else ret 0
  int consumed = 0;
  if (!fresh_dac_match(pc, &consumed)) {
    return 0;
  }
  pc += consumed;
  return TOKEN_FRESH_DAC;
}

int extension_command(int token) { // if match ret 1
  if (token != TOKEN_FRESH_DAC) {
    return 0;
  }
  int16 port = token_expression();
  if (_g.err) return 1;
  if (token_getCode() != TOKEN_COMMA) {
    command_error(ERR_SYNTAX_ERROR);
    return 1;
  }
  int16 value = token_expression();
  if (_g.err) return 1;
  token_end();
  IJB_dac(port, value);
  return 1;
}

#endif
