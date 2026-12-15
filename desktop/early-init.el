;;; early-init.el --- XOS startup -*- lexical-binding: t; -*-
(setq package-enable-at-startup nil
      inhibit-startup-screen t
      frame-inhibit-implied-resize t)
(when (fboundp 'menu-bar-mode) (menu-bar-mode -1))
(when (fboundp 'tool-bar-mode) (tool-bar-mode -1))
(when (fboundp 'scroll-bar-mode) (scroll-bar-mode -1))
