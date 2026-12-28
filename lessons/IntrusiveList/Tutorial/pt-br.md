# Lista Duplamente Encadeada Intrusiva & Free-List Embutida

## Índice

1. [Visão Geral](#visão-geral)
2. [Quando Swap-and-Pop Não Basta](#quando-swap-and-pop-não-basta)
3. [Nós Externos (`std::list`) vs. Hooks Embutidos](#nós-externos-stdlist-vs-hooks-embutidos)
4. [Abordagens Ingênuas: `std::vector::erase` e `std::list`](#abordagens-ingênuas-stdvectorerase-e-stdlist)
5. [Design Otimizado: `IntrusiveArenaList`](#design-otimizado-intrusivearenalist)
6. [Resultados do Benchmark](#resultados-do-benchmark)
7. [Armadilhas Comuns](#armadilhas-comuns)
8. [Diagnóstico e Profiling](#diagnóstico-e-profiling)
9. [Resumo](#resumo)

---

## Visão Geral

Em `VectorVsList`, o swap-and-pop remove elementos em $O(1)$ destruindo a ordem relativa. Em filas ordenadas como timers, escalonadores ou caches LRU, a ordem precisa ser preservada com remoção arbitrária e `touch_front` em $O(1)$.

Esta lição compara três estruturas que preservam ordem em 50.000 elementos e 50.000 operações de remoção + reinserção:

- `VectorOrderQueue`: `std::vector<uint32_t>` com `std::find` + `erase` ($O(n)$).
- `StdListQueue`: `std::list<uint32_t>` com tabela de iteradores (aloca nó no heap por inserção).
- `IntrusiveArenaList`: Arena contígua `std::vector<Node>` com índices `prev`/`next` de 32 bits embutidos e free-list $O(1)$.

---

## Quando Swap-and-Pop Não Basta

O swap-and-pop move o último elemento para a posição removida, alterando a ordem. Quando ordem FIFO ou LRU é requisito, é preciso desvincular nós em $O(1)$ sem pagar `new`/`delete` por elemento.

---

## Nós Externos (`std::list`) vs. Hooks Embutidos

```mermaid
flowchart LR
    L1["Nó heap std::list (prev*, next*, value)"] --> L2["nó espalhado no heap"]
    A["IntrusiveArenaList: std::vector<Node> contíguo"] --> N0["[0] value, prev, next, active"]
    N0 --> N1["[1] value, prev, next, active"]
    F["free_head_ (slots reciclados, 0 allocs)"] --> N1
```

Embutir índices `prev`/`next` de 32 bits diretamente na arena elimina chamadas `malloc`/`free` por nó e reduz o custo de encadeamento de 16 bytes (dois ponteiros 64-bit) para 8 bytes.

---

## Abordagens Ingênuas: `std::vector::erase` e `std::list`

1. **`VectorOrderQueue`**: Busca linear + `memmove` leva `449,74 ms` (escalado de 5.000 ops).
2. **`StdListQueue`**: Mantém remoção/splice em $O(1)$ com iteradores, mas aloca e libera nó no heap a cada remoção + inserção (`4,69 ms`).

---

## Design Otimizado: `IntrusiveArenaList`

```cpp
bool erase(uint32_t idx) {
    if (idx >= nodes_.size() || !nodes_[idx].active) return false;
    unlink(idx);
    nodes_[idx].active = false;
    nodes_[idx].prev = kNullIndex;
    nodes_[idx].next = free_head_;
    free_head_ = idx;
    --size_;
    return true;
}

uint32_t push_back(uint32_t value) {
    if (free_head_ == kNullIndex) return kNullIndex;
    const uint32_t idx = free_head_;
    free_head_ = nodes_[idx].next;
    Node& n = nodes_[idx];
    n.value = value; n.active = true; n.prev = tail_; n.next = kNullIndex;
    if (tail_ != kNullIndex) nodes_[tail_].next = idx;
    else head_ = idx;
    tail_ = idx;
    ++size_;
    return idx;
}
```

Tanto `erase` quanto `push_back` rodam em $O(1)$ estrito com zero alocações no heap após a construção.

---

## Resultados do Benchmark

Medido com `build/IntrusiveList_benchmark` (GCC 13.3 `-O2`, 50.000 elementos, 50.000 operações de erase + reinserção):

| Estrutura | Tempo (ms) | vs `std::list` | vs `std::vector::erase` |
|---|---:|---:|---:|
| `VectorOrderQueue` (escalado) | 449,74 | - | 1,00x |
| `StdListQueue` | 4,69 | 1,00x | 95,89x |
| `IntrusiveArenaList` | 0,52 | 9,07x | 869,25x |

---

## Armadilhas Comuns

1. **Remoção dupla de handle**: Sem checar `nodes_[idx].active` (ou geração), remover um slot reciclado corrompe `free_head_`.
2. **Esgotamento da arena**: Uma arena fixa retorna `kNullIndex` quando cheia; dimensione para o pico ativo ou trate o retorno.
3. **Esquecer `head_` / `tail_`**: Remover o primeiro ou último nó exige atualizar `head_ = n.next` ou `tail_ = n.prev`.

---

## Diagnóstico e Profiling

- **ASan/UBSan (`./scripts/check`)**: Valida limites e integridade dos links em 2.000 inserções, remoções centrais, `touch_front` e reúso da free-list.
- **Paridade exata**: Confirma que `IntrusiveArenaList` mantém a mesma sequência de `std::vector` e `std::list`.

---

## Resumo

| Estrutura | Preserva Ordem? | Remoção no Meio | Alloc por Op | Tempo (50k ops) |
|---|---|---|---|---:|
| `std::vector::erase` | Sim | $O(n)$ | 0 | 449,74 ms |
| `std::list` + handles | Sim | $O(1)$ | Sim (`malloc`/`free`) | 4,69 ms |
| `IntrusiveArenaList` | Sim | $O(1)$ | 0 | 0,52 ms (`9,07x` / `869,25x`) |
