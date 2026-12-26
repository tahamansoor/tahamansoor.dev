import { useEffect, useState } from 'react'
import { ApiError } from './api'

type State<T> = { key: string; data?: T; error?: ApiError | Error }

/**
 * Loads data when `key` changes. `reload()` fetches again.
 * `loading` is derived, so a changed key never shows the previous key's data.
 */
export function useFetch<T>(key: string, load: () => Promise<T>) {
  const [tick, setTick] = useState(0)
  const [state, setState] = useState<State<T>>({ key: '' })
  const want = `${key}#${tick}`

  useEffect(() => {
    let live = true
    load().then(
      (data) => live && setState({ key: want, data }),
      (error) => live && setState({ key: want, error }),
    )
    return () => {
      live = false
    }
    // `load` is a fresh closure each render; `key` identifies what it fetches.
    // oxlint-disable-next-line react-hooks/exhaustive-deps
  }, [want])

  const done = state.key === want
  return {
    data: done ? state.data : undefined,
    error: done ? state.error : undefined,
    loading: !done,
    reload: () => setTick((t) => t + 1),
  }
}
