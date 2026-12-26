import { api } from '../api'
import { ErrorNote, Loading } from '../components/Status'
import { useFetch } from '../hooks'

export function Projects() {
  const projects = useFetch('projects', api.projects)

  return (
    <>
      <h1>projects</h1>
      {projects.loading && <Loading />}
      {projects.error && <ErrorNote error={projects.error} />}
      {projects.data?.map((p) => (
        <article className="box" key={p.id}>
          <h3>{p.href ? <a href={p.href}>{p.name}</a> : p.name}</h3>
          <p>{p.blurb}</p>
          {p.tags && <span className="tag">{p.tags}</span>}
        </article>
      ))}
    </>
  )
}
