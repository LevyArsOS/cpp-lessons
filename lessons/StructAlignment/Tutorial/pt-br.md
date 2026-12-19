# Alinhamento de Structs, Remoção de Padding e Separação Hot/Cold em C++20

## Índice

- [Introdução](#introdução)
- [O Que Realmente Acontece por Baixo dos Panos?](#o-que-realmente-acontece-por-baixo-dos-panos)
- [Passo a Passo do Código](#passo-a-passo-do-código)
  - [1. `PaddedEntity` (120 Bytes)](#1-paddedentity-120-bytes)
  - [2. `CompactEntity` (104 Bytes, Ordenado por Alinhamento)](#2-compactentity-104-bytes-ordenado-por-alinhamento)
  - [3. `HotEntity` + `ColdEntity` (24 Bytes Quentes)](#3-hotentity--coldentity-24-bytes-quentes)
- [Resultados do Benchmark](#resultados-do-benchmark)
- [Armadilhas Comuns e Quando NÃO Usar](#armadilhas-comuns-e-quando-não-usar)
- [Como Diagnosticar Padding em Structs](#como-diagnosticar-padding-em-structs)
- [Tabela Resumo Comparativa](#tabela-resumo-comparativa)

---

## Introdução

Compiladores C++ inserem **bytes invisíveis de padding** entre membros de uma struct para garantir que cada campo fique em um endereço divisível pelo seu alinhamento natural (`alignof(double) == 8`, `alignof(int32_t) == 4`), arredondando o `sizeof(T)` final para múltiplo do maior alinhamento. Intercalar `bool` de 1 byte com `double` de 8 bytes desperdiça memória e expulsa dados quentes da cache line de 64 bytes.

Esta lição compara `PaddedEntity` (`120 B`), `CompactEntity` ordenado (`104 B`) e a separação hot/cold com `HotEntity` (`24 B`) em **100.000 entidades x 500 frames**.

---

## O Que Realmente Acontece por Baixo dos Panos?

1. **Regras de Alinhamento:** Em `PaddedEntity`, `bool active` (offset 0) seguido de `double x` (offset 8) força **7 bytes de padding**. Repetir isso com `uint8_t team`, `bool dirty` e `int16_t flags` desperdiça 16 bytes em relação a `CompactEntity`.
2. **Ocupação de Cache Line:** Mesmo ordenado, carregar 64 bytes de metadados frios dentro de `CompactEntity` (`104 B`) faz menos de 1 entidade caber por cache line. Separar `HotEntity` (`24 B`) coloca **2,67 entidades quentes por cache line**, reduzindo 100.000 entidades para `2,29 MB` (cabendo no cache L3!).

| Grupo de Campos | Offset `PaddedEntity` | Offset `CompactEntity` |
|---|---:|---:|
| `x`, `y`, `id` (alinhados a 8 B) | Espalhados (`8`, `24`, `40`) | `0`, `8`, `16` |
| `health`, `flags`, `team`, `tag`, `active`, `dirty` | Intercalados com 16 B de padding | `24..33` (0 padding interno) |

```mermaid
flowchart LR
    subgraph Padded["PaddedEntity (120 B = 11.44 MB / 100k)"]
        P1["bool + 7B pad + double + uint8 + 7B pad + ... + 64B cold"] --> P2["< 1 entidade / cache line 64B"]
    end

    subgraph Compact["CompactEntity (104 B = 9.92 MB / 100k)"]
        C1["Ordenado 8B -> 4B -> 2B -> 1B + 64B cold"] --> C2["0 padding interno"]
    end

    subgraph Hot["HotEntity (24 B = 2.29 MB / 100k)"]
        H1["Apenas x, y, health, active, dirty, flags"] --> H2["2.67 entidades / cache line (1.72x mais rápido)"]
    end
```

---

## Passo a Passo do Código

### 1. `PaddedEntity` (120 Bytes)

Em [struct_alignment.hpp](../include/struct_alignment.hpp), `PaddedEntity` intercala `bool`, `double`, `uint8_t`, `int32_t`, `uint64_t` e `int16_t` junto com `std::array<uint8_t, 64> cold_metadata`.

### 2. `CompactEntity` (104 Bytes, Ordenado por Alinhamento)

Ordenar os mesmos campos por alinhamento decrescente (`8 -> 4 -> 2 -> 1`) remove todas as lacunas internas (`offsetof(CompactEntity, x) == 0`, `y == 8`, `id == 16`, `health == 24`, `flags == 28`, `team == 30`, `tag == 31`, `active == 32`, `dirty == 33`).

### 3. `HotEntity` + `ColdEntity` (24 Bytes Quentes)

Mover `id`, `team`, `tag` e `cold_metadata` para `ColdEntity` reduz `HotEntity` para **24 bytes**, mantendo o loop por frame (`update_entities`) focado apenas nos campos quentes.

---

## Resultados do Benchmark

Medido com `./build/StructAlignment_benchmark` (`g++ 13.3.0 -std=c++20 -O2`) com 100.000 entidades x 500 frames:

| Layout | `sizeof` (B) | Memória (100k) | Tempo (ms) | Speedup |
|---|---:|---:|---:|---:|
| `PaddedEntity` | 120 | 11.44 MB | 94.136 | 1.00x |
| `CompactEntity` | 104 | 9.92 MB | 88.042 | 1.07x |
| `HotEntity` (hot/cold split) | **24** | **2.29 MB** | **54.856** | **1.72x** |

---

## Armadilhas Comuns e Quando NÃO Usar

- **NUNCA use `#pragma pack(1)` em structs de simulação na memória:** Structs packed geram acessos desalinhados, quebram atômicos e falham no UBSan. Reordene os membros.
- **NÃO separe campos frios se todo frame lê ambos:** Se o loop principal acessar `HotEntity` e `ColdEntity` sempre juntos, duas buscas reduzem o ganho.

---

## Como Diagnosticar Padding em Structs

1. **Use `static_assert(sizeof(T) == ...)` e `offsetof(T, member)`** nos testes para detectar regressões de padding.
2. **Compile com `-Wpadded`** ou inspecione o layout com `pahole`.

---

## Tabela Resumo Comparativa

| Critério | `PaddedEntity` | `CompactEntity` | `HotEntity` (Hot/Cold Split) |
|---|---|---|---|
| `sizeof(Entity)` | 120 B | 104 B (-13.3%) | **24 B (-80.0%)** |
| Footprint (100k entidades) | 11.44 MB | 9.92 MB | **2.29 MB** |
| Tempo (500 frames) | 94.136 ms | 88.042 ms (1.07x) | **54.856 ms (1.72x)** |
| Portabilidade | C++20 padrão | C++20 padrão | C++20 padrão |
