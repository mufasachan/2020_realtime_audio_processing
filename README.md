# Realtime audio processing (reverb and delay)

> [!NOTE]
> This repo is based on the [rtaudio](https://github.com/thestk/rtaudio) library. More, Pr. [Thomas Hueber](https://github.com/thueber/) provided base code (`Data.cpp/hpp`) and start of `duplex.cpp` also technical assistance. It was a short solo project with most of the code (not counting rtaudio) was provided by Pr. Thomas Hueber. 

Use rtaudio to process stream input and output used by the `duplex.cpp` `main` function. The file `tests/imples` is a reverb effect that can process the input signal. For processing, the `Data` class manages two buffers and processes these buffers based on rtaudio streams (input and output) with the reverb impulse response. 

Two method are used to process the audio signal: classic convolution product or classic complex product based on FFT. **Note regarding complex functions**, that FFT is not implemented by me, only complex product was implemented by me.

Assignment was to manage the buffers lifes and processing (buffer IO and convolution/FFT) to reverb host sound input.

## Build and Usage

```bash
mkdir build && cd build
cmake .. -DRTAUDIO_BUILD_TESTING=ON
# duplex lives in build/tests/duplex, needs `imples` in the cwd. 
```

```bash
usage: duplex buffer_size impulsion_size est_frequence
     buffer_size = frames' number in a buffer,
     impulsion_size = frames' number in ./imples,
     est_frequence = Use FFT or convolution for processing
```

> [!CAUTION]
> I do not know the number of `double` (`MY_TYPE` in the code) has `imples`, so binary cannot be run. Could be investigated though ...
