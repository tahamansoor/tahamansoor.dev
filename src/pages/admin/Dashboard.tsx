import { Link, useNavigate } from 'react-router'
import { api, fmtDate } from '../../api'
import { useAuth } from '../../authContext'
import { ErrorNote, Loading } from '../../components/Status'
import { useFetch } from '../../hooks'

export function Dashboard() {
  const { user, logout } = useAuth()
  const navigate = useNavigate()
  const posts = useFetch('admin:posts', api.admin.posts)
  const projects = useFetch('admin:projects', api.admin.projects)

  const signOut = async () => {
    await logout()
    navigate('/admin/login')
  }

  return (
    <>
      <div className="row">
        <h1>admin</h1>
        <span className="tag">
          signed in as {user} ·{' '}
          <button className="linklike" onClick={signOut}>
            sign out
          </button>
        </span>
      </div>

      <div className="row">
        <h2>posts</h2>
        <Link className="btn" to="/admin/posts/new">
          + new post
        </Link>
      </div>
      {posts.loading && <Loading />}
      {posts.error && <ErrorNote error={posts.error} />}
      <ul className="toc">
        {posts.data?.map((p) => (
          <li key={p.id}>
            <Link to={`/admin/posts/${p.id}`}>{p.title}</Link>
            <span className={p.published ? 'pill live' : 'pill'}>{p.published ? 'published' : 'draft'}</span>
            <span className="leader" />
            <span className="meta">{fmtDate(p.updated_at)}</span>
          </li>
        ))}
      </ul>

      <div className="row">
        <h2>projects</h2>
        <Link className="btn" to="/admin/projects/new">
          + new project
        </Link>
      </div>
      {projects.loading && <Loading />}
      {projects.error && <ErrorNote error={projects.error} />}
      <ul className="toc">
        {projects.data?.map((p) => (
          <li key={p.id}>
            <Link to={`/admin/projects/${p.id}`}>{p.name}</Link>
            <span className="leader" />
            <span className="meta">order {p.sort_order}</span>
          </li>
        ))}
      </ul>
    </>
  )
}
