export type Post = {
  id: number
  slug: string
  title: string
  summary: string
  body?: string
  published: boolean
  created_at: number
  updated_at: number
}

export type Project = {
  id: number
  name: string
  blurb: string
  tags: string
  href: string | null
  sort_order: number
  created_at: number
}

export type PostInput = Pick<Post, 'slug' | 'title' | 'summary' | 'published'> & { body: string }
export type ProjectInput = Pick<Project, 'name' | 'blurb' | 'tags' | 'href' | 'sort_order'>

export class ApiError extends Error {
  status: number
  constructor(status: number, message: string) {
    super(message)
    this.status = status
  }
}

async function req<T>(method: string, path: string, body?: unknown): Promise<T> {
  const res = await fetch(path, {
    method,
    headers: body === undefined ? undefined : { 'Content-Type': 'application/json' },
    body: body === undefined ? undefined : JSON.stringify(body),
  })
  const data = await res.json().catch(() => null)
  if (!res.ok) throw new ApiError(res.status, data?.error ?? res.statusText)
  return data as T
}

export const api = {
  posts: () => req<Post[]>('GET', '/api/posts'),
  post: (slug: string) => req<Post>('GET', `/api/posts/${encodeURIComponent(slug)}`),
  projects: () => req<Project[]>('GET', '/api/projects'),

  admin: {
    me: () => req<{ username: string }>('GET', '/api/admin/me'),
    login: (username: string, password: string) =>
      req<{ username: string }>('POST', '/api/admin/login', { username, password }),
    logout: () => req<{ ok: boolean }>('POST', '/api/admin/logout'),

    posts: () => req<Post[]>('GET', '/api/admin/posts'),
    getPost: (id: number) => req<Post>('GET', `/api/admin/posts/${id}`),
    createPost: (p: PostInput) => req<Post>('POST', '/api/admin/posts', p),
    updatePost: (id: number, p: PostInput) => req<Post>('PUT', `/api/admin/posts/${id}`, p),
    deletePost: (id: number) => req<{ ok: boolean }>('DELETE', `/api/admin/posts/${id}`),

    projects: () => req<Project[]>('GET', '/api/admin/projects'),
    getProject: (id: number) => req<Project>('GET', `/api/admin/projects/${id}`),
    createProject: (p: ProjectInput) => req<Project>('POST', '/api/admin/projects', p),
    updateProject: (id: number, p: ProjectInput) => req<Project>('PUT', `/api/admin/projects/${id}`, p),
    deleteProject: (id: number) => req<{ ok: boolean }>('DELETE', `/api/admin/projects/${id}`),
  },
}

export const fmtDate = (ts: number) => new Date(ts * 1000).toISOString().slice(0, 10)
