import art from '../assets/cat.txt?raw'

const CLASS: Record<string, string> = {
  '#': 'c-outline',
  '░': 'c-shadow',
  '%': 'c-orange',
  '.': 'c-cream',
  '+': 'c-mid',
}

// Group consecutive characters of the same class into one span.
const LINES = art
  .trimEnd()
  .split('\n')
  .map((line, row) => {
    const runs: { cls: string; text: string }[] = []
    for (const ch of line) {
      const cls = CLASS[ch] ?? ''
      const last = runs[runs.length - 1]
      if (last && last.cls === cls) last.text += ch
      else runs.push({ cls, text: ch })
    }
    return { row, runs }
  })

export function Cat() {
  return (
    <pre className="cat" role="img" aria-label="A pixel-art cat curled up, drawn in text">
      {LINES.map(({ row, runs }) => (
        <span key={row} aria-hidden="true">
          {runs.map((r, i) => (
            <span key={i} className={r.cls}>
              {r.text}
            </span>
          ))}
          {'\n'}
        </span>
      ))}
    </pre>
  )
}
