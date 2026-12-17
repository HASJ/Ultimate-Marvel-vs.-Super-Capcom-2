# pyjson

Paths in this page are relative to `tools/c`.

- `pyjson`: Python's `json` module: `pyjson_loads` (with the same `JSONDecodeError` texts), `pyjson_dumps` (indent, `sort_keys`, `ensure_ascii`, float `repr`) and `pyjson_equal` (`==`), over a value tree whose objects keep insertion order.
  Integers are int64 only, and a lone surrogate is an error.
  Its numbers go through `pyfloat`.
