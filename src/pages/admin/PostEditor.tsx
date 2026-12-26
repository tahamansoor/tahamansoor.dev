import { useState, type FormEvent } from 'react'
import { Link, useNavigate, useParams } from 'react-router'
import { api, type Post, type PostInput } from '../../api'
import { ErrorNote, Loading } from '../../components/Status'
import { Markdown } from '../../components/Markdown'
import { useFetch } from '../../hooks'
import { DeleteButton } from './DeleteButton'

const slugify = (s: string) =>
  s
    .toLowerCase()
    .replace(/[^a-z0-9]+/g, '-')
    .replace(/^-+|-+$/g, '')
    .slice(0, 80)

export function PostEditor() {
  const { id } = useParams()
  const postId = id ? Number(id) : null
  const loaded = useFetch(`admin:post:${id ?? 'new'}`, () =>
    postId ? api.admin.getPost(postId) : Promise.resolve(null),
  )

  if (loaded.loading) return <Loading />
  if (loaded.error) return <ErrorNote error={loaded.error} />
  // key remounts the form when switching between posts, so state starts from the loaded post
  return <PostForm key={id ?? 'new'} postId={postId} initial={loaded.data ?? null} />
}

function PostForm({ postId, initial }: { postId: number | null; initial: Post | null }) {
  const navigate = useNavigate()
  const [title, setTitle] = useState(initial?.title ?? '')
  const [slug, setSlug] = useState(initial?.slug ?? '')
  const [slugTouched, setSlugTouched] = useState(!!initial)
  const [summary, setSummary] = useState(initial?.summary ?? '')
  const [body, setBody] = useState(initial?.body ?? '')
  const [published, setPublished] = useState(initial?.published ?? false)
  const [preview, setPreview] = useState(false)
  const [error, setError] = useState('')
  const [busy, setBusy] = useState(false)
  const [saved, setSaved] = useState(false)

  const onTitle = (v: string) => {
    setTitle(v)
    if (!slugTouched) setSlug(slugify(v))
  }

  const run = async (fn: () => Promise<unknown>, then: () => void) => {
    setBusy(true)
    setError('')
    try {
      await fn()
      then()
    } catch (err) {
      setError(err instanceof Error ? err.message : 'something went wrong')
      setBusy(false)
    }
  }

  const save = (e: FormEvent) => {
    e.preventDefault()
    const input: PostInput = { slug, title, summary, body, published }
    run(
      () => (postId ? api.admin.updatePost(postId, input) : api.admin.createPost(input)),
      () => {
        if (postId) {
          setBusy(false)
          setSaved(true)
        } else {
          navigate('/admin')
        }
      },
    )
  }

  return (
    <>
      <h1>{postId ? 'edit post' : 'new post'}</h1>
      <form className="form" onSubmit={save} onChange={() => setSaved(false)}>
        <label>
          title
          <input value={title} onChange={(e) => onTitle(e.target.value)} maxLength={200} required />
        </label>
        <label>
          slug <span className="tag">/blog/{slug || '…'}</span>
          <input
            value={slug}
            onChange={(e) => {
              setSlugTouched(true)
              setSlug(e.target.value)
            }}
            pattern="[a-z0-9\-]+"
            title="lowercase letters, digits and hyphens"
            maxLength={80}
            required
          />
        </label>
        <label>
          summary
          <input value={summary} onChange={(e) => setSummary(e.target.value)} maxLength={500} />
        </label>

        <div className="row">
          <span>body (markdown)</span>
          <button type="button" className="linklike" onClick={() => setPreview((p) => !p)}>
            {preview ? '← edit' : 'preview →'}
          </button>
        </div>
        {preview ? (
          <div className="preview">
            <Markdown>{body || '*nothing to preview*'}</Markdown>
          </div>
        ) : (
          <textarea value={body} onChange={(e) => setBody(e.target.value)} rows={20} maxLength={200000} />
        )}

        <label className="check">
          <input type="checkbox" checked={published} onChange={(e) => setPublished(e.target.checked)} />
          published (visible on the public site)
        </label>

        {error && <p className="error" role="alert">{error}</p>}
        {saved && <p className="ok">saved.</p>}
        <div className="actions">
          <button className="btn primary" disabled={busy}>
            {busy ? 'saving…' : 'save'}
          </button>
          <Link className="btn" to="/admin">
            back
          </Link>
          {postId && (
            <DeleteButton
              busy={busy}
              onConfirm={() => run(() => api.admin.deletePost(postId), () => navigate('/admin'))}
            />
          )}
        </div>
      </form>
    </>
  )
}
