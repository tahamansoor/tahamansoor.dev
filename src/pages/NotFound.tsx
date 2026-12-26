import { Link } from 'react-router'

export function NotFound() {
  return (
    <>
      <h1>404</h1>
      <p>nothing lives at this address.</p>
      <Link to="/">← back home</Link>
    </>
  )
}
