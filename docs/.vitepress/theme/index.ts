import DefaultTheme from 'vitepress/theme';
import { h } from 'vue';
import HeroNebula from './HeroNebula.vue';
import './custom.css';

export default {
  ...DefaultTheme,
  Layout() {
    return h(DefaultTheme.Layout, null, {
      'home-hero-before': () => h(HeroNebula),
    });
  },
};
