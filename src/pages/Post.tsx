import { Link, useParams } from 'react-router'
import { ApiError, api, fmtDate } from '../api'
import { Markdown } from '../components/Markdown'
import { ErrorNote, Loading } from '../components/Status'
import { useFetch } from '../hooks'
import { NotFound } from './NotFound'

export function Post() {
  const { slug = '' } = useParams()
  const post = useFetch(`post:${slug}`, () => api.post(slug))

  if (post.loading) return <Loading />
  if (post.error instanceof ApiError && post.error.status === 404) return <NotFound />
  if (post.error) return <ErrorNote error={post.error} />
  if (!post.data) return null

  return (
    <article>
      <h1>{post.data.title}</h1>
      <p className="tag">{fmtDate(post.data.created_at)}</p>
      <Markdown>{post.data.body ?? ''}</Markdown>
      <p>
        <Link to="/blog">← all posts</Link>
      </p>
    </article>
  )
}
