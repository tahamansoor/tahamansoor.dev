import { useState, type FormEvent } from 'react'
import { Link, useNavigate, useParams } from 'react-router'
import { api, type Project } from '../../api'
import { ErrorNote, Loading } from '../../components/Status'
import { useFetch } from '../../hooks'
import { DeleteButton } from './DeleteButton'

export function ProjectEditor() {
  const { id } = useParams()
  const projectId = id ? Number(id) : null
  const loaded = useFetch(`admin:project:${id ?? 'new'}`, () =>
    projectId ? api.admin.getProject(projectId) : Promise.resolve(null),
  )

  if (loaded.loading) return <Loading />
  if (loaded.error) return <ErrorNote error={loaded.error} />
  return <ProjectForm key={id ?? 'new'} projectId={projectId} initial={loaded.data ?? null} />
}

function ProjectForm({ projectId, initial }: { projectId: number | null; initial: Project | null }) {
  const navigate = useNavigate()
  const [name, setName] = useState(initial?.name ?? '')
  const [blurb, setBlurb] = useState(initial?.blurb ?? '')
  const [tags, setTags] = useState(initial?.tags ?? '')
  const [href, setHref] = useState(initial?.href ?? '')
  const [order, setOrder] = useState(String(initial?.sort_order ?? 0))
  const [error, setError] = useState('')
  const [busy, setBusy] = useState(false)

  const run = async (fn: () => Promise<unknown>) => {
    setBusy(true)
    setError('')
    try {
      await fn()
      navigate('/admin')
    } catch (err) {
      setError(err instanceof Error ? err.message : 'something went wrong')
      setBusy(false)
    }
  }

  const save = (e: FormEvent) => {
    e.preventDefault()
    const input = { name, blurb, tags, href: href.trim() || null, sort_order: Number(order) || 0 }
    run(() => (projectId ? api.admin.updateProject(projectId, input) : api.admin.createProject(input)))
  }

  return (
    <>
      <h1>{projectId ? 'edit project' : 'new project'}</h1>
      <form className="form" onSubmit={save}>
        <label>
          name
          <input value={name} onChange={(e) => setName(e.target.value)} maxLength={100} required />
        </label>
        <label>
          blurb
          <textarea value={blurb} onChange={(e) => setBlurb(e.target.value)} rows={3} maxLength={500} />
        </label>
        <label>
          tags <span className="tag">free text, e.g. react · c · sqlite</span>
          <input value={tags} onChange={(e) => setTags(e.target.value)} maxLength={200} />
        </label>
        <label>
          link <span className="tag">optional, http(s) only</span>
          <input type="url" value={href} onChange={(e) => setHref(e.target.value)} maxLength={300} />
        </label>
        <label>
          order <span className="tag">lower numbers come first</span>
          <input type="number" value={order} onChange={(e) => setOrder(e.target.value)} />
        </label>

        {error && <p className="error" role="alert">{error}</p>}
        <div className="actions">
          <button className="btn primary" disabled={busy}>
            {busy ? 'saving…' : 'save'}
          </button>
          <Link className="btn" to="/admin">
            back
          </Link>
          {projectId && <DeleteButton busy={busy} onConfirm={() => run(() => api.admin.deleteProject(projectId))} />}
        </div>
      </form>
    </>
  )
}
