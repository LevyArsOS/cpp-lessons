# Grade Espacial Plana & Particionamento por Prefix-Sum

## Índice

1. [Visão Geral](#visão-geral)
2. [Por que Grades `vector<vector<T>>` Desperdiçam Cache](#por-que-grades-vectorvectort-desperdiçam-cache)
3. [Arquitetura de Grade Plana com Prefix-Sum](#arquitetura-de-grade-plana-com-prefix-sum)
4. [Abordagens Ingênuas: Força Bruta e `VectorCellGrid`](#abordagens-ingênuas-força-bruta-e-vectorcellgrid)
5. [Design Otimizado: `FlatSpatialGrid`](#design-otimizado-flatspatialgrid)
6. [Resultados do Benchmark](#resultados-do-benchmark)
7. [Armadilhas Comuns](#armadilhas-comuns)
8. [Diagnóstico e Profiling](#diagnóstico-e-profiling)
9. [Resumo](#resumo)

---

## Visão Geral

Testar todos os pares de $N = 10.000$ círculos 2D em movimento exige $49.995.000$ checagens de distância por frame. Uma solução comum coloca um `std::vector<uint32_t>` em cada célula da grade, mas milhares de vetores separados no heap causam pointer chasing durante consultas $3 \times 3$.

Esta lição compara três abordagens em 10.000 círculos x 10 frames:

- `find_collisions_brute_force`: Loop aninhado $O(n^2)$.
- `VectorCellGrid`: `std::vector<std::vector<uint32_t>>` limpo e preenchido todo frame.
- `FlatSpatialGrid`: Layout por counting-sort e prefix-sum em vetores planos pré-alocados com zero alocações no heap por frame.

---

## Por que Grades `vector<vector<T>>` Desperdiçam Cache

No `VectorCellGrid`, uma grade $75 \times 75$ mantém 5.625 objetos `std::vector<uint32_t>` independentes. Cada célula não vazia aponta para uma região separada do heap, forçando saltos de ponteiro ao ler a vizinhança $3 \times 3$.

---

## Arquitetura de Grade Plana com Prefix-Sum

`FlatSpatialGrid` armazena todos os índices de entidades em um único vetor contíguo (`sorted_entities_`), particionado por `cell_offsets_`:

```mermaid
flowchart LR
    C["Passo 1: Conta corpos por célula -> cell_counts_[cell]++"] --> P["Passo 2: Prefix sum -> cell_offsets_[cell]"]
    P --> S["Passo 3: Distribui corpo i -> sorted_entities_[write_cursors_[cell]++]"]
    S --> Q["Consulta 3x3: percorre sorted_entities_[begin..end) sequencialmente"]
```

Como `sorted_entities_` é contíguo, varrer todas as entidades de uma célula lê sequencialmente da cache L1 sem indireção.

---

## Abordagens Ingênuas: Força Bruta e `VectorCellGrid`

1. **Força bruta**: Loop aninhado simples (`440,99 ms` para 10 frames), limitado pela complexidade $O(n^2)$.
2. **`VectorCellGrid`**: Chama `c.clear()` em 5.625 vetores e `push_back()` por entidade (`14,71 ms`), ainda pagando indireção de ponteiros por célula.

---

## Design Otimizado: `FlatSpatialGrid`

```cpp
void rebuild(std::span<const Circle2D> bodies) {
    std::fill(cell_counts_.begin(), cell_counts_.end(), 0);
    for (size_t i = 0; i < bodies.size(); ++i) {
        const int cx = clamp_coord(static_cast<int>(std::floor(bodies[i].x * inv_cell_size_)), cols_);
        const int cy = clamp_coord(static_cast<int>(std::floor(bodies[i].y * inv_cell_size_)), rows_);
        const uint32_t cell = static_cast<uint32_t>(cy * cols_ + cx);
        entity_cells_[i] = cell;
        ++cell_counts_[cell];
    }

    uint32_t running = 0;
    for (size_t c = 0; c < cell_counts_.size(); ++c) {
        cell_offsets_[c] = running;
        write_cursors_[c] = running;
        running += cell_counts_[c];
    }
    cell_offsets_[cell_counts_.size()] = running;

    for (uint32_t i = 0; i < static_cast<uint32_t>(bodies.size()); ++i) {
        sorted_entities_[write_cursors_[entity_cells_[i]]++] = i;
    }
}
```

Durante `query_pairs`, cada corpo `i` percorre `cell_offsets_[cell] .. cell_offsets_[cell + 1]` na janela $3 \times 3$ e só testa `j > i` para emitir cada par colidente uma única vez.

---

## Resultados do Benchmark

Medido com `build/SpatialGrid_benchmark` (GCC 13.3 `-O2`, 10.000 corpos x 10 frames):

| Estratégia | Tempo (ms) | Speedup | Pares |
|---|---:|---:|---:|
| `BruteForce` | 440,99 | 1,00x | 8.540 |
| `VectorCellGrid` | 14,71 | 29,99x | 8.540 |
| `FlatSpatialGrid` | 13,77 | 32,02x | 8.540 |

---

## Armadilhas Comuns

1. **Entidades maiores que `cell_size / 2`**: A busca $3 \times 3$ assume raio até metade da célula; corpos maiores exigem janela maior ou inserção em múltiplas células.
2. **Coordenadas fora do mundo**: Corpos fora de `[0, world_size)` geram índices negativos ou inválidos sem clamping para `[0, cols - 1]` e `[0, rows - 1]`.
3. **Aglomeração densa**: Se milhares de entidades caírem na mesma célula, o intervalo `[begin, end)` daquela célula degrada localmente para $O(k^2)$.

---

## Diagnóstico e Profiling

- **ASan/UBSan (`./scripts/check`)**: Garante que `cell_offsets_` e `sorted_entities_` respeitam limites em casos vazios, bordas e 10 mil corpos.
- **Rastreamento de alocações**: Todos os cinco vetores de `FlatSpatialGrid` são dimensionados no construtor; `rebuild()` e `query_pairs()` fazem zero alocações no heap.

---

## Resumo

| Estratégia | Layout de Memória | Alocações/Frame | Tempo (10k x 10 frames) |
|---|---|---|---|
| `BruteForce` | `Circle2D[]` plano | 0 | 440,99 ms |
| `VectorCellGrid` | 5.625 `std::vector`s separados | 0 após warmup | 14,71 ms (`29,99x`) |
| `FlatSpatialGrid` | `sorted_entities_` único contíguo | 0 | 13,77 ms (`32,02x`) |
