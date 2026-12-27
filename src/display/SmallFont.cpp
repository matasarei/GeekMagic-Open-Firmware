// The only copy of the display library's 5 x 7 letters, see include/display/small_font.h
#include <pgmspace.h>

#undef FONT5X7_H
#define static  // the library's header makes them private to one file
#include <font/glcdfont.h>
#undef static
