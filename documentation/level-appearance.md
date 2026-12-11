# Level appearance

Each level's JSON sidecar can configure terrain colors in `theme`:

```json
{
    "theme": {
        "defaultColor": [0.0, 0.0, 1.0],
        "blockColor": [0.0, 1.0, 0.0],
        "sideGradient": true
    }
}
```

`sideGradient` is an optional boolean, defaulting to `false`. When enabled,
each exposed terrain block side blends from `blockColor` at its lower edge to
`defaultColor` at its upper edge. Each face spans the full gradient, including
steps between different terrain heights. It does not change horizontal surfaces
or floating cubes. When disabled or omitted, terrain sides retain their existing
solid colors.

Outer boundary walls always blend between these two colors, independently of
`sideGradient`. Reload the level after changing its metadata.
