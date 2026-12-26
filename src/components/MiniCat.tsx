import { useEffect, useState } from 'react'
import sleepArt from '../assets/cat-sleep.txt?raw'

const CLASS: Record<string, string> = {
  '#': 'c-outline',
  '%': 'c-orange',
  '.': 'c-cream',
  '+': 'c-mid',
  z: 'c-z',
  Z: 'c-z',
}

// Single-character pixels, drawn two characters wide so proportions hold.
const FRAMES = sleepArt
  .trim()
  .split('\n===\n')
  .map((f) => f.split('\n').map((row) => [...row].flatMap((c) => [c, c])))
const LAST = FRAMES.length - 1

// Floating z's as [row, col, char] in doubled-character coordinates.
const ZS: [number, number, string][] = [
  [7, 14, 'z'],
  [4, 19, 'Z'],
  [1, 25, 'Z'],
]

const STEP_MS = 130
const Z_MS = 800

function build(frame: number, z: number) {
  const grid = FRAMES[frame].map((r) => [...r])
  for (const [r, c, ch] of ZS.slice(0, z)) if (grid[r]) grid[r][c] = ch
  return grid.map((chars, row) => {
    const runs: { cls: string; text: string }[] = []
    for (const ch of chars) {
      const cls = CLASS[ch] ?? ''
      const last = runs[runs.length - 1]
      if (last && last.cls === cls) last.text += ch
      else runs.push({ cls, text: ch })
    }
    return { row, runs }
  })
}

const cache = new Map<string, ReturnType<typeof build>>()
function get(frame: number, z: number) {
  const key = `${frame}:${z}`
  let v = cache.get(key)
  if (!v) cache.set(key, (v = build(frame, z)))
  return v
}

const reduced = () => window.matchMedia('(prefers-reduced-motion: reduce)').matches

/** Small cat that sits on top of its parent: asleep with z's when `sleeping`, awake otherwise. */
export function MiniCat({ sleeping }: { sleeping: boolean }) {
  const target = sleeping ? LAST : 0
  const [frame, setFrame] = useState(target)
  const [z, setZ] = useState(sleeping ? 3 : 0)

  // walk the frames toward the target pose (settle down / wake up)
  useEffect(() => {
    if (frame === target) return
    const t = setTimeout(
      () => setFrame(reduced() ? target : frame + Math.sign(target - frame)),
      reduced() ? 0 : STEP_MS,
    )
    return () => clearTimeout(t)
  }, [frame, target])

  // once asleep, let the z's float; hide them when awake
  useEffect(() => {
    if (frame !== LAST || !sleeping) {
      const t = setTimeout(() => setZ(0), 0)
      return () => clearTimeout(t)
    }
    if (reduced()) {
      const t = setTimeout(() => setZ(3), 0)
      return () => clearTimeout(t)
    }
    const t = setTimeout(() => setZ((n) => (n + 1) % 4), Z_MS)
    return () => clearTimeout(t)
  }, [frame, sleeping, z])

  return (
    <pre className="mini-cat text-sm" aria-hidden="true">
      {get(frame, z).map(({ row, runs }) => (
        <span key={row}>
          {runs.map((r, k) => (
            <span key={k} className={r.cls}>
              {r.text}
            </span>
          ))}
          {'\n'}
        </span>
      ))}
    </pre>
  )
}
