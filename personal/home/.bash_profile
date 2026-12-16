#
# ~/.bash_profile
#

[[ -f ~/.bashrc ]] && . ~/.bashrc


# BEGIN opam configuration
# This is useful if you're using opam as it adds:
#   - the correct directories to the PATH
#   - auto-completion for the opam binary
# This section can be safely removed at any time if needed.
test -r '/home/l/.opam/opam-init/init.sh' && . '/home/l/.opam/opam-init/init.sh' > /dev/null 2> /dev/null || true
# END opam configuration

# Added by LM Studio CLI (lms)
export PATH="$PATH:/home/l/.lmstudio/bin"
# End of LM Studio CLI section

