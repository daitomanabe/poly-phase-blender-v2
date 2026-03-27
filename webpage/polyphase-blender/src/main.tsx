import React from 'react';
import ReactDOM from 'react-dom/client';
import { App } from './App';
import './styles/global.css';

declare global {
  interface Window {
    __PPB_BOOT_STATUS__?: {
      markReady: () => void;
      showError?: (title: string, detail: string) => void;
    };
  }
}

ReactDOM.createRoot(document.getElementById('root')!).render(
  <React.StrictMode>
    <App />
  </React.StrictMode>,
);

window.setTimeout(() => {
  window.__PPB_BOOT_STATUS__?.markReady();
}, 0);
