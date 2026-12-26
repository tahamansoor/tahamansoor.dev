import { useEffect } from 'react'
import { Navigate, Outlet } from 'react-router'
import { useAuth } from '../../authContext'
import { Loading } from '../../components/Status'

export function RequireAuth() {
  const { user, check } = useAuth()
  useEffect(check, [check])

  if (user === undefined) return <Loading />
  if (user === null) return <Navigate to="/admin/login" replace />
  return <Outlet />
}
