import ReactMarkdown from 'react-markdown'
import remarkGfm from 'remark-gfm'

/** Renders post markdown. Raw HTML is dropped and unsafe URL schemes are blocked by default. */
export function Markdown({ children }: { children: string }) {
  return (
    <div className="md">
      <ReactMarkdown
        remarkPlugins={[remarkGfm]}
        skipHtml
        components={{
          a({ node: _node, href, ...rest }) {
            const external = !!href && /^https?:/.test(href)
            return <a href={href} {...rest} {...(external ? { target: '_blank', rel: 'noreferrer noopener' } : {})} />
          },
        }}
      >
        {children}
      </ReactMarkdown>
    </div>
  )
}
