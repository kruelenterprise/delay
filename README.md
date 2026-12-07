# CHRONOS DELAY (ED AUDIO)

Delay modular profissional (especificação: `docs/ED_AUDIO_CHRONOS_MD.md`, v1.0). Este repositório guarda o **núcleo DSP** (C++17, só cabeçalhos, sem JUCE), que o PEDAL BOARD e o futuro plugin usam.

**Status: fase 1 do plano (ver `docs/PLANO.md`).** O que existe e foi testado, e o que ainda NÃO existe, está em `docs/PLANO.md`.

## Testes
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build --output-on-failure
```
