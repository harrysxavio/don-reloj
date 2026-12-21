# Third-party voice engine

- DiUS ESP-IDF PicoTTS port, commit [4ff043750e937587194a5cfc7c8b1bfe494183ae](https://github.com/DiUS/esp-picotts/tree/4ff043750e937587194a5cfc7c8b1bfe494183ae), Apache 2.0, Copyright 2024 DiUS Computing Pty Ltd.
- Sources and voice resources from SVOX PicoTTS, Copyright 2008–2009 SVOX AG; see the inherited notice at `pico/lib/NOTICE`. The Android upstream [contains the same locale files](https://android.googlesource.com/platform/external/svox/+/refs/heads/main/pico/lang/).
- This distribution retains only the es-ES voice pair (862,024 bytes). It keeps the vendor sources and copyright notices. Don uses a synchronous bounded render interface on its existing shared audio worker rather than the vendor FreeRTOS wrapper; the resource mapper corrects little-endian length decoding for the embedded files. No new partition or network endpoint.

Don integration initializes the local read byte in picoos_StrRead to satisfy ESP-IDF -O2 build analysis without changing short-circuit behavior.
