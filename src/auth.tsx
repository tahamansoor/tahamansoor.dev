import { useCallback, useMemo, useState, type ReactNode } from 'react'
import { api } from './api'
import { Ctx } from './authContext'

export function AuthProvider({ children }: { children: ReactNode }) {
  const [user, setUser] = useState<string | null | undefined>(undefined)
  const [checking, setChecking] = useState(false)

  // Only admin pages call this, so ordinary visitors never hit /api/admin.
  const check = useCallback(() => {
    if (checking || user !== undefined) return
    setChecking(true)
    api.admin.me().then(
      (me) => setUser(me.username),
      () => setUser(null),
    )
  }, [checking, user])

  const login = useCallback(async (username: string, password: string) => {
    const me = await api.admin.login(username, password)
    setUser(me.username)
  }, [])

  const logout = useCallback(async () => {
    await api.admin.logout().catch(() => undefined)
    setUser(null)
  }, [])

  const value = useMemo(() => ({ user, check, login, logout }), [user, check, login, logout])
  return <Ctx.Provider value={value}>{children}</Ctx.Provider>
}
