# How to compile FUZIX 

All the operations in this document are performed in a Linux environment. A basic understanding of Linux, as well as familiarity with Git and pico sdk  development, is required.

## FUZIX 1.0
```bash
git clone https://github.com/EtchedPixels/FUZIX.git
cd FUZIX

git switch --detach f0d56efd5ba70211c4c2d0b084a154fcff30ac5a

git clone  https://github.com/clockworkpi/PicoCalc.git #get patch code

git apply PicoCalc/Code/FUZIX/fuzix.patch

export PICO_SDK_PATH=/to/where/your/pico/sdk/is
cd Kernel/platform/platform-rpipico
make world

```
## FUZIX 1.1
```
git clone https://github.com/EtchedPixels/FUZIX.git
cd FUZIX
git switch --detach c1ff46910d8a3c66e19d730527e5e2493bd324c3
git clone  https://github.com/clockworkpi/PicoCalc.git #get patch code
git apply PicoCalc/Code/FUZIX/fuzix1.1.patch
export PICO_SDK_PATH=/to/where/your/pico/sdk/is

make TARGET=rpipico SUBTARGET=pico2

```

Back up your files before [installing a standalone image](../README.md) such as `build/fuzix.uf2`.

# Pre-compiled uf2
- [Pico 1 · FUZIX 1.0](../../Bin/PicoCalc%20SD/pico1-apps/PicoCalc_Fuzix_v1.0.uf2)
- [Pico 2 · FUZIX 1.1](../../Bin/PicoCalc_Fuzix_v1.1_pico2.uf2)
