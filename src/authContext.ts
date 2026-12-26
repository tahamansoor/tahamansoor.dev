import { createContext, useContext } from 'react'

export type AuthState = {
  /** undefined = not checked yet, null = signed out */
  user: string | null | undefined
  check: () => void
  login: (username: string, password: string) => Promise<void>
  logout: () => Promise<void>
}

export const Ctx = createContext<AuthState | null>(null)

export function useAuth() {
  const v = useContext(Ctx)
  if (!v) throw new Error('useAuth must be used inside AuthProvider')
  return v
}
