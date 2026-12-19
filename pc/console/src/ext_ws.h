// Copyright 2014-2024 the IchigoJam authors. All rights reserved. MIT license.

#ifndef __EXT_WS_H__
#define __EXT_WS_H__

S_INLINE void ws_out(int port, int nled, int repeat) {
  (void)port; // FreshJam has a dedicated WSLED pin; no port selection
  fresh_io.ws_nled = nled;
  fresh_io.ws_repeat = repeat;
}

#endif //__EXT_WS_H__