# False Sharing (`alignas(64)` vs Acumuladores Locais)

> Elimine quedas de desempenho de 90x em código multithread causadas por escritas independentes disputando a mesma cache line de 64 bytes entre núcleos da CPU.

## Sumário

- [O que é False Sharing?](#o-que-é-false-sharing)
- [Por que a Coerência de Cache Serializa Escritas Independentes](#por-que-a-coerência-de-cache-serializa-escritas-independentes)
- [Duas Formas de Resolver](#duas-formas-de-resolver)
- [Análise do Código](#análise-do-código)
- [Armadilhas Comuns](#armadilhas-comuns)
- [Diagnóstico e Verificação](#diagnóstico-e-verificação)
- [Resumo do Benchmark](#resumo-do-benchmark)
- [Principais Lições](#principais-lições)

## O que é False Sharing?

Threads não precisam acessar a **mesma variável** para disputar hardware. Os caches da CPU movem e invalidam memória em blocos fixos de 64 bytes chamados **cache lines**. Quando a Thread 0 escreve em `counters[0]` e a Thread 1 escreve em `counters[1]`, ambos os inteiros `uint64_t` moram lado a lado dentro da mesma cache line de 64 bytes.

Do ponto de vista do C++ não há data race — cada thread escreve em seu próprio índice. Do ponto de vista da CPU, ambos os núcleos disputam posse exclusiva da mesma cache line a cada escrita.

```mermaid
flowchart LR
    subgraph Packed["Contadores Empacotados (False Sharing)"]
        direction LR
        T0["Núcleo 0: counters[0]"] -- "invalida linha" --> CL["Única Cache Line de 64B"]
        T1["Núcleo 1: counters[1]"] -- "invalida linha" --> CL
    end
    subgraph Aligned["Alinhados / Locais (Sem Contenção)"]
        direction LR
        A0["Núcleo 0: slot[0]"] --> L0["Cache Line 0 (64B)"]
        A1["Núcleo 1: slot[1]"] --> L1["Cache Line 1 (64B)"]
    end
```

## Por que a Coerência de Cache Serializa Escritas Independentes

No protocolo de coerência MESI/MOESI:

1. O Núcleo 0 solicita a cache line em estado **Modified (M)** para gravar `counters[0]`.
2. Todos os outros núcleos com cópia daquela linha mudam para **Invalid (I)**.
3. O Núcleo 1 tenta gravar `counters[1]`, sofre cache miss no L1, espera a linha trafegar pelo barramento vindo do Núcleo 0 e invalida o Núcleo 0 em seguida.
4. Repita isso 10.000.000 de vezes por núcleo em 8 núcleos.

## Duas Formas de Resolver

1. **Padding por cache line (`alignas(64)`)**: Coloque o slot gravável de cada thread em uma struct alinhada em 64 bytes (`AlignedSlot`) para que elementos vizinhos ocupem cache lines distintas.
2. **Acumuladores locais na thread**: Mantenha o contador quente em uma variável local (registrador da CPU) durante o loop e grave o resultado no array compartilhado **uma única vez** ao final.

## Análise do Código

Em `lessons/FalseSharing/include/false_sharing.hpp`:

```cpp
struct alignas(64) AlignedSlot {
    std::uint64_t value = 0;
};

static_assert(sizeof(AlignedSlot) == 64);
```

- `run_packed_counters(threads, iters)`: Aloca `std::vector<std::uint64_t>(threads)` onde 8 contadores compartilham uma única linha de 64 bytes.
- `run_aligned_counters(threads, iters)`: Aloca `std::vector<AlignedSlot>(threads)` garantindo separação mínima de 64 bytes entre elementos.
- `run_local_accumulators(threads, iters)`: Acumula em `std::uint64_t sum = 0` local em cada thread e grava em `counters[t]` apenas ao terminar.

## Armadilhas Comuns

1. **Confundir false sharing com data race**: Sanitizers (TSan) não apontam erro em `PackedCounters`, pois cada thread acessa um índice diferente. O problema só aparece com profiling ou contadores de hardware.
2. **Usar `std::atomic` em slots empacotados**: Trocar inteiros comuns por `std::atomic<uint64_t>` não elimina false sharing — a linha continua sendo invalidada a cada escrita.
3. **Fixar `64` bytes em toda arquitetura**: Algumas CPUs (como Apple Silicon série M) usam cache lines de 128 bytes. Em código portátil C++17+, prefira `std::hardware_destructive_interference_size` quando disponível (observando avisos de ABI do compilador).
4. **Manter acumuladores por thread em struct compartilhada**: Incrementar `state.thread_stats[id].hits++` diretamente dentro de um loop quente reintroduz false sharing mesmo sem atomics ou mutexes.

## Diagnóstico e Verificação

Execute os testes com sanitizers (que validam `sizeof(AlignedSlot) == 64`, espaçamento `>= 64` bytes e paridade para 4 e 8 threads) e o benchmark em Release:

```bash
./scripts/check
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FalseSharing_benchmark -j
./build/FalseSharing_benchmark
```

No Linux, você também pode confirmar a disputa de cache line diretamente com contadores de hardware:

```bash
perf stat -e cache-misses,L1-dcache-load-misses ./build/FalseSharing_benchmark
```

## Resumo do Benchmark

AMD Ryzen 7 5800X, 8 threads × 10.000.000 iterações (`80.000.000` incrementos no total):

| Abordagem | Tempo (ms) | Soma | Speedup |
|---|---:|---:|---:|
| `PackedCounters` | 609.52 | 80000000 | 1.00x |
| `AlignedCounters` | 6.73 | 80000000 | **90.63x** |
| `LocalAccumulators` | 6.68 | 80000000 | **91.20x** |

## Principais Lições

- Nunca deixe múltiplas threads gravando em variáveis quentes diferentes dentro da mesma cache line de 64 bytes.
- Prefira acumuladores locais primeiro: não desperdiçam memória com padding e operam em registradores da CPU (`91,20x` mais rápido).
- Quando threads precisarem compartilhar um array mutável continuamente (como cursores de ring buffer ou contadores atômicos), alinhe cada slot em uma cache line inteira (`alignas(64)`, `90,63x` mais rápido).
