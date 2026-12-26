import { ApiError } from '../api'

export function Loading() {
  return <p className="tag">loading…</p>
}

export function ErrorNote({ error }: { error: Error }) {
  const offline = !(error instanceof ApiError)
  return <p className="error">{offline ? 'could not reach the server.' : error.message}</p>
}
