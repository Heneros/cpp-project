#pragma once

#include <string>

#include <sys/socket.h>

#include "stream.h"
/usr/bin/ld: CMakeFiles/echo_server_example.dir/examples/echo_server_example.cpp.o: in function `Listener::Listener(int)':
echo_server_example.cpp:(.text._ZN8ListenerC2Ei[_ZN8ListenerC2Ei]+0x2d): undefined reference to `Listener::Listener(int, int)'
/usr/bin/ld: CMakeFiles/echo_server_example.dir/examples/echo_server_example.cpp.o:(.data.rel.ro._ZTC12EchoListener0_8Listener[_ZTV12EchoListener]+0x10): undefined reference to `typeinfo for Listener'
/usr/bin/ld: CMakeFiles/echo_server_example.dir/examples/echo_server_example.cpp.o:(.data.rel.ro._ZTC12EchoListener0_8Listener[_ZTV12EchoListener]+0x48): undefined reference to `typeinfo for Listener'
/usr/bin/ld: CMakeFiles/echo_server_example.dir/examples/echo_server_example.cpp.o: in function `EchoListener::~EchoListener()':
echo_server_example.cpp:(.text._ZN12EchoListenerD1Ev[_ZN12EchoListenerD1Ev]+0x42): undefined reference to `Listener::~Listener()'
/usr/bin/ld: CMakeFiles/echo_server_example.dir/examples/echo_server_example.cpp.o:(.data.rel.ro._ZTI12EchoListener[_ZTI12EchoListener]+0x10): undefined reference to `typeinfo for Listener'
collect2: error: ld returned 1 exit status
make[2]: *** [CMakeFiles/echo_server_example.dir/build.make:98: echo_server_example] Error 1
make[2]: Leaving directory '/mnt/g/common/c++/cpp-tcp/build'
make[1]: *** [CMakeFiles/Makefile2:171: CMakeFiles/echo_server_example.dir/all] Error 2
make[1]: Leaving directory '/mnt/g/common/c++/cpp-tcp/build'
make: *** [Makefile:91: all] Error 2
make: Leaving directory '/mnt/g/common/c++/cpp-tcp/build'