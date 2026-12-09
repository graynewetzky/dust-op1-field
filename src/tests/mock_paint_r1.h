// DUST's host page test (dust_page_test.cpp): the stand-in that module/build_r6b_paint.cpp includes when it is
// compiled for the computer with OP1F_HOST defined. Every pixel the base's helpers store goes through host_put, which
// counts it and checks that it lies in the frame's 480 x 224 picture.
extern "C" void host_put(unsigned short* at, unsigned short value);
#define PUT(at, value) host_put((at), (value))
