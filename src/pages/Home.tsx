import { Link } from 'react-router'
import { api, fmtDate } from '../api'
import { Cat } from '../components/Cat'
import { ErrorNote, Loading } from '../components/Status'
import { useFetch } from '../hooks'

export function Home() {
  const posts = useFetch('posts', api.posts)

  return (
    <>
      <section className="hero">
        <div className="hero-text">
          <h1>hi, i'm taha.</h1>
          <p className="lede">
            Software engineer. I build APIs, identity
            and payments plumbing, and the occasional framework from scratch.
          </p>
          <p>
            Right now, working on KYC pipelines, request signing
            and an investment platform.
          </p>
        </div>
        <Cat />
      </section>

      <h2>latest writing</h2>
      {posts.loading && <Loading />}
      {posts.error && <ErrorNote error={posts.error} />}
      {posts.data && posts.data.length === 0 && <p className="tag">nothing here yet.</p>}
      <ul className="toc">
        {posts.data?.slice(0, 5).map((p) => (
          <li key={p.id}>
            <Link to={`/blog/${p.slug}`}>{p.title}</Link>
            <span className="leader" />
            <span className="meta">{fmtDate(p.created_at)}</span>
          </li>
        ))}
      </ul>
      <Link to="/blog">all posts →</Link>

      <h2>elsewhere</h2>
      <p>
        <Link to="/projects">projects</Link> for things I've built.
      </p>
    </>
  )
}
