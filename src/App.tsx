import { BrowserRouter, Route, Routes } from 'react-router'
import { AuthProvider } from './auth'
import { Layout } from './components/Layout'
import { Blog } from './pages/Blog'
import { Home } from './pages/Home'
import { NotFound } from './pages/NotFound'
import { Post } from './pages/Post'
import { Projects } from './pages/Projects'
import { Dashboard } from './pages/admin/Dashboard'
import { Login } from './pages/admin/Login'
import { PostEditor } from './pages/admin/PostEditor'
import { ProjectEditor } from './pages/admin/ProjectEditor'
import { RequireAuth } from './pages/admin/RequireAuth'

export default function App() {
  return (
    <BrowserRouter>
      <AuthProvider>
        <Routes>
          <Route element={<Layout />}>
            <Route index element={<Home />} />
            <Route path="projects" element={<Projects />} />
            <Route path="blog" element={<Blog />} />
            <Route path="blog/:slug" element={<Post />} />

            <Route path="admin/login" element={<Login />} />
            <Route path="admin" element={<RequireAuth />}>
              <Route index element={<Dashboard />} />
              <Route path="posts/new" element={<PostEditor />} />
              <Route path="posts/:id" element={<PostEditor />} />
              <Route path="projects/new" element={<ProjectEditor />} />
              <Route path="projects/:id" element={<ProjectEditor />} />
            </Route>

            <Route path="*" element={<NotFound />} />
          </Route>
        </Routes>
      </AuthProvider>
    </BrowserRouter>
  )
}
