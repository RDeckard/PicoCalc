# ClockworkPi's PicoMite patches for MMBasic

These instructions target the older PicoMite source pinned below.
For the Pico 1 and Pico 2 W builds with `CPU BOOTLOADER` and PCVOL1
storage support, use the [PicoMite SD installation guide](https://github.com/RDeckard/PicoMite#picocalc-builds).

All the operations in this document are performed in a Linux environment. A basic understanding of Linux, as well as familiarity with Git and pico sdk  development, is required.


```bash
git clone https://github.com/cuu/PicoMite.git
cd PicoMite

git switch --detach 7df3396dd3a1070a5459af3a04df808389bfdef8

git clone  https://github.com/clockworkpi/PicoCalc.git #get patch code
git apply PicoCalc/Code/PicoMite/PicoMite.patch
git apply PicoCalc/Code/PicoMite/PicoMite_002.patch

export PICO_SDK_PATH=/to/where/your/pico/sdk/is
mkdir build
cd build
cmake ..
make
```
[Back up your files](../README.md) before installing the standalone `PicoMite.uf2` from the build directory.

# Pre-compiled uf2

[PicoMite builds in Bin](../../Bin/PicoMite/README.md) and [the Pico 1 SD image](../../Bin/PicoCalc%20SD/pico1-apps/PicoMite_v6.02.01b4_beta.uf2) are prebuilt versions. Their revisions may differ from the patched source above.


# MMBasic License

```
<COPYRIGHT HOLDERS>  Geoff Graham, Peter Mather
Copyright (c) 2021, <COPYRIGHT HOLDERS> All rights reserved. 
Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met: 
1.	Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.
2.	Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer
    in the documentation and/or other materials provided with the distribution.
3.	The name MMBasic be used when referring to the interpreter in any documentation and promotional material and the original copyright message be displayed 
    on the console at startup (additional copyright messages may be added).
4.	All advertising materials mentioning features or use of this software must display the following acknowledgement: This product includes software developed 
    by the <copyright holder>.
5.	Neither the name of the <copyright holder> nor the names of its contributors may be used to endorse or promote products derived from this software 
    without specific prior written permission.
THIS SOFTWARE IS PROVIDED BY <COPYRIGHT HOLDERS> AS IS AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL <COPYRIGHT HOLDERS> BE LIABLE FOR ANY DIRECT, 
INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; 
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, 
OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```
