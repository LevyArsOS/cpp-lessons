# Sistema de Jobs por Blocos & False Sharing

## Índice

1. [Visão Geral](#visão-geral)
2. [Por que Paralelismo Ingênuo Falha em Structs Pequenas](#por-que-paralelismo-ingênuo-falha-em-structs-pequenas)
3. [Modelo de Dados e Passo de Integração](#modelo-de-dados-e-passo-de-integração)
4. [Anti-Padrões: Mutex Granular e Stride Intercalado](#anti-padrões-mutex-granular-e-stride-intercalado)
5. [Design Otimizado: Pool Persistente e Blocos Contíguos](#design-otimizado-pool-persistente-e-blocos-contíguos)
6. [Resultados do Benchmark](#resultados-do-benchmark)
7. [Armadilhas Comuns](#armadilhas-comuns)
8. [Diagnóstico e Profiling](#diagnóstico-e-profiling)
9. [Resumo](#resumo)

---

## Visão Geral

Paralelizar um loop de física ou entidades em C++ exige mais do que criar threads com `std::thread`. Locks por entidade adicionam milhões de barreiras atômicas, criar threads por frame desperdiça tempo do escalonador do SO e distribuir índices intercalados (`i += num_threads`) causa **false sharing** em linhas de cache de 64 bytes.

Esta lição compara quatro estratégias em 200.000 structs `RigidBody` (32 bytes cada) simuladas por 50 frames em 16 threads de hardware:

- `update_single_thread`: Loop sequencial de referência.
- `update_fine_mutex`: Lock de `std::mutex` por elemento.
- `update_interleaved_stride`: Threads por frame com passo igual ao número de threads.
- `ChunkedJobSystem`: Pool persistente de workers puxando blocos contíguos de 2.048 elementos via contador atômico.

---

## Por que Paralelismo Ingênuo Falha em Structs Pequenas

Uma `RigidBody` de 32 bytes coloca dois corpos em cada linha de cache de 64 bytes. Quando threads intercalam índices (`thread 0` processa `0, 16, 32...` e `thread 1` processa `1, 17, 33...`), corpos vizinhos escritos por núcleos diferentes compartilham a mesma linha de cache.

```mermaid
flowchart LR
    subgraph Line["Linha de Cache de 64 Bytes (bodies[0] + bodies[1])"]
        B0["bodies[0] (32 B)"]
        B1["bodies[1] (32 B)"]
    end
    T0["Worker 0"] -- "Escrita intercalada -> invalida Worker 1" --> B0
    T1["Worker 1"] -- "Escrita intercalada -> invalida Worker 0" --> B1
    Q["Contador Atômico (next_chunk_)"] --> C0["Worker 0: [0..2047] (64 KB)"]
    Q --> C1["Worker 1: [2048..4095] (64 KB)"]
```

No `ChunkedJobSystem`, cada worker obtém uma fatia de 2.048 elementos (`64 KB = 1.024` linhas de cache) usando `next_chunk_.fetch_add(1, std::memory_order_relaxed)`, garantindo posse exclusiva de cache line e prefetching sequencial.

---

## Modelo de Dados e Passo de Integração

Cada corpo é uma struct de 32 bytes (`8 * float`) atualizada por `step_body`:

```cpp
struct RigidBody {
    float x{}, y{}, z{}, vx{}, vy{}, vz{};
    float drag{0.995f};
    uint32_t active{1};
};

inline void step_body(RigidBody& b, float dt) noexcept {
    if (b.active == 0) return;
    b.vx *= b.drag;
    b.vy *= b.drag;
    b.vz *= b.drag;
    b.x += b.vx * dt;
    b.y += b.vy * dt;
    b.z += b.vz * dt;
}
```

---

## Anti-Padrões: Mutex Granular e Stride Intercalado

1. **`std::mutex` por elemento (`update_fine_mutex`)**:
   Adquirir e liberar um mutex por entidade executa 200.000 operações atômicas RMW por frame (10.000.000 em 50 frames), levando `749,71 ms` (`43x` mais lento que sequencial).
2. **Stride intercalado (`update_interleaved_stride`)**:
   Usar `i = t; i < n; i += threads` cria threads a cada frame e coloca structs de 32 bytes de threads diferentes na mesma linha de cache, levando `72,11 ms` (`4,3x` mais lento que 1 thread).

---

## Design Otimizado: Pool Persistente e Blocos Contíguos

`ChunkedJobSystem` cria `num_workers_` threads persistentes uma única vez no construtor e coordena frames via contador de geração (`generation_`) e índice atômico (`next_chunk_`):

```cpp
template <typename Fn>
void parallel_for(size_t count, size_t chunk_size, Fn&& fn) {
    if (count == 0) return;
    const size_t eff_chunk = std::max<size_t>(1, chunk_size);
    const size_t num_chunks = (count + eff_chunk - 1) / eff_chunk;
    auto job = [&](size_t begin, size_t end) { fn(begin, end); };
    std::function<void(size_t, size_t)> erased(job);
    {
        std::lock_guard<std::mutex> lock(wake_mtx_);
        current_fn_ = &erased;
        total_count_ = count;
        chunk_size_ = eff_chunk;
        num_chunks_ = num_chunks;
        next_chunk_.store(0, std::memory_order_relaxed);
        active_workers_.store(num_workers_, std::memory_order_relaxed);
        ++generation_;
    }
    wake_cv_.notify_all();

    std::unique_lock<std::mutex> done_lock(done_mtx_);
    done_cv_.wait(done_lock, [this]() {
        return active_workers_.load(std::memory_order_acquire) == 0;
    });
}
```

Cada worker consome blocos com `next_chunk_.fetch_add(1, std::memory_order_relaxed)`, executa `(*fn)(begin, end)` sequencialmente em `[begin, end)` e notifica `done_cv_` quando `active_workers_` chega a zero.

---

## Resultados do Benchmark

Medido com `JobSystem_benchmark` (GCC 13.3 `-O3`, 200.000 entidades x 50 frames, 16 threads):

| Estratégia | Tempo (ms) | vs 1-Thread | vs Chunked |
|---|---:|---:|---:|
| `FineMutexUpdater` (escalado) | 749,71 | 0,02x | 43,21x mais lento |
| `InterleavedStrideUpdater` | 72,11 | 0,23x | 4,16x mais lento |
| `SingleThreadUpdater` | 16,70 | 1,00x | 0,96x |
| `ChunkedJobSystem` (2048) | 17,35 | 0,96x | 1,00x |

---

## Armadilhas Comuns

1. **Criar `std::thread` por frame**: Criar e destruir threads custa dezenas de microssegundos por thread; reutilize sempre um pool persistente.
2. **Paralelizar kernels muito leves**: Quando 1 frame leva apenas ~0,33 ms em 1 thread (`16,70 ms / 50`), acordar condition variables e esperar barreiras empata com o cálculo. Paralelize passes mais pesados.
3. **Esquecer `join()` no destrutor**: Marque `stop_ = true` sob o mutex, chame `notify_all()` e faça `join()` em todos os workers antes de destruir os dados.

---

## Diagnóstico e Profiling

- **ThreadSanitizer (`-fsanitize=thread`)**: Confirma ausência de data races em `next_chunk_`, `active_workers_` e `generation_`.
- **`perf c2c` / `perf stat` (Linux)**: Mede eventos HITM (Hit Modified) para diferenciar false sharing (`InterleavedStrideUpdater`) de blocos privados (`ChunkedJobSystem`).
- **ASan/UBSan (`./scripts/check`)**: Valida segurança de memória e limites em casos de borda (vetor vazio, tamanho primo, múltiplos tamanhos de bloco).

---

## Resumo

| Estratégia | Sincronização | Localidade de Cache | Resultado (50 frames) |
|---|---|---|---|
| `FineMutexUpdater` | Mutex por entidade | Destruída pelo tráfego de locks | 749,71 ms |
| `InterleavedStrideUpdater` | Spawn por frame | False sharing severo | 72,11 ms |
| `SingleThreadUpdater` | Nenhuma | Prefetch sequencial L1/L2 | 16,70 ms |
| `ChunkedJobSystem` (2048) | Pool persistente + blocos atômicos | Blocos privados de 64 KB | 17,35 ms (`4,16x` vs intercalado) |
