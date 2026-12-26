import { useState } from 'react'
import { NavLink, Outlet } from 'react-router'
import { MiniCat } from './MiniCat'
import './Layout.css'

const NAV = [
  { to: '/', label: 'home', end: true },
  { to: '/blog', label: 'blog' },
  { to: '/projects', label: 'projects' },
]

const YEAR = new Date().getFullYear()

type Theme = 'dark' | 'light'

export function Layout() {
  const [theme, setTheme] = useState<Theme>(
    () => (document.documentElement.dataset.theme as Theme) || 'dark',
  )

  const toggle = () => {
    const next: Theme = theme === 'dark' ? 'light' : 'dark'
    document.documentElement.dataset.theme = next
    localStorage.setItem('theme', next)
    setTheme(next)
  }

  return (
    <div className="page">
      <header className="topbar">
        <nav className="nav" aria-label="Main">
          {NAV.map((n) => (
            <NavLink key={n.to} to={n.to} end={n.end}>
              {n.label}
            </NavLink>
          ))}
        </nav>
      </header>
      <div className="toggle-wrap">
        <MiniCat sleeping={theme === 'dark'} />
        <button
          type="button"
          className="toggle"
          onClick={toggle}
          aria-label={`Switch to ${theme === 'dark' ? 'light' : 'dark'} theme`}
        >
          {theme === 'dark' ? '○ light' : '● dark'}
        </button>
      </div>
      <main>
        <Outlet />
      </main>
      <footer className="footer">
        <span>© {YEAR} taha mansoor</span>
        <span>
          <a href="https://github.com/tahamansoor">github</a> ·{' '}
          <a href="https://linkedin.com/in/tahamansoor1">linkedin</a>
        </span>
      </footer>
    </div>
  )
}
