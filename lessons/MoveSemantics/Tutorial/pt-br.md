# Semântica de Movimento (`std::move`), `noexcept` e NRVO em C++20

## Índice

- [Introdução](#introdução)
- [O Que Realmente Acontece por Baixo dos Panos?](#o-que-realmente-acontece-por-baixo-dos-panos)
- [Passo a Passo do Código](#passo-a-passo-do-código)
  - [1. `CopyOnlyChunk` (Baseline Regra dos 3)](#1-copyonlychunk-baseline-regra-dos-3)
  - [2. `MovableChunk` (Regra dos 5 com `noexcept`)](#2-movablechunk-regra-dos-5-com-noexcept)
  - [3. NRVO em Funções Fábrica](#3-nrvo-em-funções-fábrica)
- [Resultados do Benchmark](#resultados-do-benchmark)
- [Armadilhas Comuns e Quando NÃO Usar](#armadilhas-comuns-e-quando-não-usar)
- [Como Diagnosticar Cópias Ocultas](#como-diagnosticar-cópias-ocultas)
- [Tabela Resumo Comparativa](#tabela-resumo-comparativa)

---

## Introdução

Tipos que possuem recursos no heap — como chunks de navmesh, caminhos de waypoints ou buffers de áudio — gerenciam um ponteiro (`Waypoint* data_`). Sem semântica de movimento, passar ou expandir um `std::vector` desses objetos aloca um novo buffer de 16 KB e copia todos os elementos a cada transferência e realocação.

Implementar construtor e operador de movimento marcados como `noexcept` transforma uma cópia de 16 KB em uma troca de ponteiro $O(1)$ (`std::exchange`), rodando **676.00x mais rápido** no benchmark.

---

## O Que Realmente Acontece por Baixo dos Panos?

Quando `MovableChunk(MovableChunk&& other) noexcept` executa:
1. Ele transfere `other.data_` e `other.size_` com `std::exchange(other.data_, nullptr)` e `std::exchange(other.size_, 0)`.
2. Nenhuma alocação no heap ocorre; o objeto movido fica em estado vazio válido e seguro para destruição (`delete[] nullptr` é no-op).
3. Marcar **`noexcept`** garante que `std::move_if_noexcept` do `std::vector` mova os elementos ao crescer a capacidade, em vez de fazer fallback para cópia profunda.

```mermaid
flowchart LR
    subgraph Copy["CopyOnlyChunk (24.130 ms)"]
        C1["source[i] (16 KB no heap)"] --> C2["new Waypoint[1024]"]
        C2 --> C3["std::copy_n (3.023 cópias profundas)"]
    end

    subgraph Move["MovableChunk noexcept (0.036 ms)"]
        M1["source[i] (data_ = 0x1000)"] --> M2["std::exchange(data_, nullptr)"]
        M2 --> M3["dst.data_ = 0x1000 (0 cópias, O(1))"]
    end
```

---

## Passo a Passo do Código

### 1. `CopyOnlyChunk` (Baseline Regra dos 3)

Em [move_semantics.hpp](../include/move_semantics.hpp), `CopyOnlyChunk` define apenas cópia e destrutor. Inserir 1.000 chunks em um `std::vector` em crescimento dispara **3.023 cópias profundas** (`24.130 ms`).

### 2. `MovableChunk` (Regra dos 5 com `noexcept`)

`MovableChunk` adiciona as operações de movimento `noexcept`:

```cpp
MovableChunk(MovableChunk&& other) noexcept
    : size_(std::exchange(other.size_, 0)),
      data_(std::exchange(other.data_, nullptr)) {
    ++move_count_;
}
```

### 3. NRVO em Funções Fábrica

`make_chunk` usa `return chunk;` diretamente (nunca `return std::move(chunk);`), permitindo que a Named Return Value Optimization (NRVO) construa o objeto direto no slot do chamador.

---

## Resultados do Benchmark

Medido com `./build/MoveSemantics_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) com 1.000 chunks x 1.024 waypoints e crescimento do `std::vector`:

| Estratégia | Tempo (ms) | Speedup | Cópias Profundas | Movimentos |
|---|---:|---:|---:|---:|
| `CopyOnlyChunk` (cópia profunda) | 24.130 | 1.00x | 3,023 | 0 |
| `MovableChunk` (movimento `noexcept`) | **0.036** | **676.00x** | **0** | 3,023 |

---

## Armadilhas Comuns e Quando NÃO Usar

- **Esquecer `noexcept` no construtor de movimento:** O `std::vector` volta a **copiar** os elementos durante realocações se o move constructor não for `noexcept`. Use `static_assert(std::is_nothrow_move_constructible_v<T>)`.
- **`return std::move(local);` bloqueia NRVO:** Retornar a variável local pelo nome permite ao compilador eliminar até o movimento.
- **`std::move` em objeto `const` vira cópia silenciosa:** `const T&&` casa com `const T&` (construtor de cópia).

---

## Como Diagnosticar Cópias Ocultas

1. **Instrumente contadores de cópia/movimento** ou marque o copy constructor com `= delete` temporariamente em tipos críticos.
2. **Use `static_assert(std::is_nothrow_move_constructible_v<T>)`** em todo tipo dono de recurso armazenado em `std::vector`.

---

## Tabela Resumo Comparativa

| Critério | `CopyOnlyChunk` | `MovableChunk` (`noexcept`) |
|---|---|---|
| Complexidade da transferência | $O(N)$ (`new` + `std::copy_n`) | **$O(1)$ (`std::exchange`)** |
| Crescimento do `std::vector` | Cópia profunda de cada item | **Movimento (`std::move_if_noexcept`)** |
| Tempo do pipeline (1.000 chunks) | 24.130 ms | **0.036 ms (676.00x mais rápido)** |
| Cópias profundas executadas | 3,023 | **0** |
