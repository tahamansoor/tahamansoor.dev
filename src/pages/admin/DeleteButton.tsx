import { useState } from 'react'

/** Two-step delete without a browser dialog: click once to arm, again to confirm. */
export function DeleteButton({ onConfirm, busy }: { onConfirm: () => void; busy: boolean }) {
  const [armed, setArmed] = useState(false)
  return armed ? (
    <>
      <button type="button" className="btn danger" disabled={busy} onClick={onConfirm}>
        really delete?
      </button>
      <button type="button" className="btn" onClick={() => setArmed(false)}>
        cancel
      </button>
    </>
  ) : (
    <button type="button" className="btn danger" onClick={() => setArmed(true)}>
      delete
    </button>
  )
}
