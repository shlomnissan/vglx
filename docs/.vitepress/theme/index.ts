import DefaultTheme from 'vitepress/theme'
import type { Theme } from 'vitepress'
import { h } from 'vue'
import ArticleLayout from './ArticleLayout.vue'
import HeroNebula from './HeroNebula.vue'
import './custom.css'

export default {
  extends: DefaultTheme,
  enhanceApp({ app }) {
    app.component('ArticleLayout', ArticleLayout)
  },
  Layout() {
    return h(DefaultTheme.Layout, null, {
      'home-hero-before': () => h(HeroNebula),
    })
  },
} satisfies Theme
