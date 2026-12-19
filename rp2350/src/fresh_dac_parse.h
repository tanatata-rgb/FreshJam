// Pure matcher for the DAC extension keyword.
// Kept free of BASIC/Pico dependencies so host tests can include it.
#ifndef __FRESH_DAC_PARSE_H__
#define __FRESH_DAC_PARSE_H__

// If s starts with the DAC keyword (case-insensitive; spaces between
// the letters are skipped, as in the main token matcher), store the
// number of consumed characters in *consumed and return 1.
// A letter immediately after DAC (e.g. DACX) is not a match, so
// ordinary variables D/A/C and sequences such as DA=... are untouched.
static inline int fresh_dac_match(const char* s, int* consumed) {
  static const char keyword[3] = {'D', 'A', 'C'};
  int i = 0;
  for (int k = 0; k < 3; k++) {
    while (s[i] == ' ') {
      i++;
    }
    char c = s[i];
    if (c >= 'a' && c <= 'z') {
      c = (char)(c - 'a' + 'A');
    }
    if (c != keyword[k]) {
      return 0;
    }
    i++;
  }
  char next = s[i];
  if ((next >= 'A' && next <= 'Z') || (next >= 'a' && next <= 'z')) {
    return 0;
  }
  *consumed = i;
  return 1;
}

#endif
