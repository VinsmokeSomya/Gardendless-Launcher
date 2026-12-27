// SPDX-License-Identifier: Apache-2.0
import { createApp } from 'vue';
import Antd from 'ant-design-vue';
import 'ant-design-vue/dist/reset.css';
import './Toolbox.css';
import Shell from './Shell.vue';

const app = createApp(Shell);
app.config.globalProperties.$isDarkMode = true;   // the makers' tools ask their website for this
app.provide('i18nLanguage', 'en');
app.use(Antd).mount('#app');
