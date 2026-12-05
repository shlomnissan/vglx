import DefaultTheme from 'vitepress/theme'
import { defineAsyncComponent, h } from 'vue'
import GitHubStars from './GitHubStars.vue'
import HeroNebula from './HeroNebula.vue'
import './custom.css'

const HomeUpdates = import.meta.env.DEV
  ? defineAsyncComponent(() => import('./HomeUpdates.vue'))
  : null

export default {
  ...DefaultTheme,
  Layout() {
    return h(DefaultTheme.Layout, null, {
      'nav-bar-content-after': () => h(GitHubStars),
      'home-hero-before': () => h(HeroNebula),
      'home-features-after': () => HomeUpdates && h(HomeUpdates),
    })
  },
}
