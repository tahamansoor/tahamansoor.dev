import { Link } from 'react-router'
import { api, fmtDate } from '../api'
import { ErrorNote, Loading } from '../components/Status'
import { useFetch } from '../hooks'

export function Blog() {
  const posts = useFetch('posts', api.posts)

  return (
    <>
      <h1>blog</h1>
      {posts.loading && <Loading />}
      {posts.error && <ErrorNote error={posts.error} />}
      {posts.data && posts.data.length === 0 && <p className="tag">no posts yet.</p>}
      <ul className="toc">
        {posts.data?.map((p) => (
          <li key={p.id}>
            <Link to={`/blog/${p.slug}`}>{p.title}</Link>
            <span className="leader" />
            <span className="meta">{fmtDate(p.created_at)}</span>
          </li>
        ))}
      </ul>
    </>
  )
}
