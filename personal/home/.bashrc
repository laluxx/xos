#
# ~/.bashrc
#

codex1 () {
    CODEX_HOME="$HOME/.codex-acc1" codex -c 'cli_auth_credentials_store="file"' "$@"
}



# If not running interactively, don't do anything
[[ $- != *i* ]] && return

export EDITOR="emacsclient"



### Ctrl+Backspace : same behavior as Alt+Backspace

bind '"\C-h": backward-kill-word'

# Extended terminal keyboard sequences
bind '"\e[127;5u": backward-kill-word'      # CSI-u
bind '"\e[27;5;127~": backward-kill-word'  # xterm modifyOtherKeys


# ### Colorscheme

# export PS1="\[\033[38;2;151;158;171m\]\u@\h:\w\$ \[\033[0m\]"  # Foreground #979eab
# echo -ne '\033]11;#282c34\007'  # Background #282c34 (might not work in all terminals)

# # ANSI Color definitions (0-15)
# BLACK='\033[38;2;40;44;52m'        # color0  #282c34
# RED='\033[38;2;255;108;107m'       # color1  #ff6c6b
# GREEN='\033[38;2;152;195;121m'     # color2  #98c379
# YELLOW='\033[38;2;229;192;123m'    # color3  #e5c07b
# BLUE='\033[38;2;97;175;239m'       # color4  #61afef
# MAGENTA='\033[38;2;236;190;123m'   # color5  #ECBE7B
# CYAN='\033[38;2;86;182;194m'       # color6  #56b6c2
# WHITE='\033[38;2;151;158;171m'     # color7  #979eab
# BR_BLACK='\033[38;2;57;62;72m'     # color8  #393e48
# BR_RED='\033[38;2;209;154;102m'    # color9  #d19a66
# BR_GREEN='\033[38;2;86;182;194m'   # color10 #56b6c2
# BR_YELLOW='\033[38;2;229;192;123m' # color11 #e5c07b
# BR_BLUE='\033[38;2;97;175;239m'    # color12 #61afef
# BR_MAGENTA='\033[38;2;190;80;70m'  # color13 #be5046
# BR_CYAN='\033[38;2;86;182;194m'    # color14 #56b6c2
# BR_WHITE='\033[38;2;171;178;191m'  # color15 #abb2bf

# RESET='\033[0m'

# # Apply to PS1 with color codes
# PS1="\[$BLUE\]\u\[$RESET\]@\[$GREEN\]\h\[$RESET\]:\[$YELLOW\]\w\[$RESET\]\$ "



alias claude="claude --dangerously-skip-permissions"
alias codex="codex --dangerously-bypass-approvals-and-sandbox --search"
codex1 () {
    CODEX_HOME="$HOME/.codex-acc1" codex -c 'cli_auth_credentials_store="file"' "$@"
}

alias freepi="npx -y free-pi-cli@latest --src mvalentsev-github-io"

alias grep='grep --color=auto'
# PS1='[\u@\h \W]\$ '

PS1="\[\033[31m\][\[\033[1;37m\]ERROR\[\033[31m\]]\[\033[0m\] "


# RUST
export PATH="$PATH:/$HOME/.cargo/bin"


# CARP
export CARP_DIR="/home/l/Downloads/test/carp-v0.5.5-x86_64-linux/carp-v0.5.5-x86_64-linux"
export PATH="$CARP_DIR/bin:$PATH"

# STACK
export PATH="$HOME/.local/bin:$PATH"


#filc
# export PATH="$PATH:$HOME/Downloads/filc-0.674-linux-x86_64/build/bin"
export FILC_DIR="$HOME/Downloads/filc-0.674-linux-x86_64"
export PATH="$FILC_DIR/build/bin:$PATH"

# Pokeget
export POKEGET_SHINY_RATE=256

bind -x '"\C-xb": pokeget-ban-last'
bind -x '"\C-x\C-j": direx'


if [[ "$TERM" == "xterm-kitty" ]]; then
    pokeget random --save-last-name --hide-name

    # Name this kitty tab after the pokemon that was just spawned in it
    _poke_name=$(< "$HOME/.config/pokeget/last-name")
    if [[ -n "$_poke_name" ]]; then
        if [[ -n "$KITTY_LISTEN_ON" ]]; then
            kitty @ set-tab-title "$_poke_name" >/dev/null 2>&1
        else
            # Remote control not available: fall back to the window title
            printf '\033]2;%s\007' "$_poke_name"
        fi
    fi
    unset _poke_name
fi

alias ls='ls --color=always'
alias get='sudo pacman -S'
alias up='sudo pacman -Syu'
alias sbu='sudo pacman -Rns'
alias ..='c ..'

alias debug="coredumpctl debug -1 --debugger-arguments='-batch -ex \"x/10i \$rip\"'"

alias L='dust .'
alias l='lsd --tree'
alias l1='lsd --tree --depth=1'
alias l2='lsd --tree --depth=2'
alias l3='lsd --tree --depth=3'
alias l4='lsd --tree --depth=4'
alias l5='lsd --tree --depth=5'
alias ff='fc-list : family | cut -d',' -f1 | fzf'
alias d='dust'



mel () {
    echo "<3"
}



lfcd () {
    tmp="$(mktemp)"
    lf -last-dir-path="$tmp" "$@"
    if [ -f "$tmp" ]; then
        dir="$(cat "$tmp")"
        rm -f "$tmp"
        [ -d "$dir" ] && [ "$dir" != "$(pwd)" ] && c "$dir"
    fi
}


hz() {
    if [ "$#" -ne 3 ] || ! [[ "$1" =~ ^[0-9]+$ ]] || ! [[ "$2" =~ ^[0-9]+$ ]] || ! [[ "$3" =~ ^[0-9]+$ ]]; then
        echo "Usage: hz [refresh rate] [width] [height]"
        return 1
    fi

    local refresh_rate=$1
    local width=$2
    local height=$3
    local resolution="${width}x${height}"
    local connected_display=$(xrandr | grep ' connected' | awk '{print $1}')

    xrandr --output "$connected_display" --mode "$resolution" --rate "$refresh_rate"
}

function own() {
    for file in $@
    do
        cp $file ~/.local/bin/
    done
}


function clone() {
    local github_account="laluxx"
    git clone "https://github.com/${github_account}/$1.git"
}

function mdir () {
    command mkdir -p "$@" && c "${@: -1}" && c
}

function c() {
    local dir="$1"
    if [[ -z "$dir" ]]; then
        dir="."
    fi

    clear
    if [[ ! -d "$dir" ]]; then
        mkdir -p "$dir"
    fi
    cd "$dir"

    if [[ "$PWD" == "$HOME" ]]; then
        exa -la
    elif [[ "$PWD" == "$HOME/xos" ]]; then
        exa -la
    elif [[ "$PWD" == "$HOME/Desktop/test" ]]; then
        exa -la
    elif [[ "$PWD" == "$HOME/Desktop/pulls/dotfiles/.config" ]]; then
        exa -la
    else
        local subdir
        local use_l=false
        for subdir in $(find . -maxdepth 1 -type d)
        do
            if [[ $(find $subdir -maxdepth 1 -type d | wc -l) -eq 1 && $(find $subdir -maxdepth 1 -type f | wc -l) -gt 0 ]]; then
                use_l=true
                break
            fi
        done

        if [[ "$use_l" == true ]]; then
            l
        else
            lsd
        fi
    fi
}

penv() {
    case "$1" in
        -s|--source)
            if [ -n "$2" ]; then
                # Create the virtual environment
                python3 -m venv "$2"

                # Source the virtual environment
                source "$2/bin/activate"
            else
                echo "Please provide a name for the environment."
            fi
            ;;
        -d|--delete)
            if [ -n "$2" ]; then
                # Check if in the environment
                if [[ "$VIRTUAL_ENV" == *"$2"* ]]; then
                    echo "Please deactivate the environment before deleting it."
                else
                    # Ask for confirmation before deleting the virtual environment
                    echo "Are you sure you want to delete the virtual environment $2? [y/N] "
                    read confirm
                    if [ "$confirm" = "y" ] || [ "$confirm" = "Y" ]; then
                        rm -rf "$2"
                        echo "Virtual environment $2 deleted."
                    else
                        echo "Operation canceled."
                    fi
                fi
            else
                echo "Please provide the name of the environment to delete."
            fi
            ;;
        -l|--list)
            # List all virtual environments in the current directory
            echo "Virtual environments in the current directory:"
            find . -type d -name "bin" -exec dirname {} \; 2>/dev/null
            ;;
        -q|--quit)
            # Deactivate the current environment
            if [ -n "$VIRTUAL_ENV" ]; then
                deactivate
            else
                echo "No virtual environment is active."
            fi
            ;;
        *)
            echo "Usage:"
            echo "  penv -s, --source <env_name>  # Create and source a virtual environment"
            echo "  penv -d, --delete <env_name>  # Delete a virtual environment"
            echo "  penv -l, --list               # List all virtual environments in the current directory"
            echo "  penv -q, --quit               # Deactivate the current environment"
            ;;
    esac
}

function ex()
{
    if [ -f $1 ] ; then
        case $1 in
            *.tar.bz2)   tar xjf $1   ;;
            *.tar.gz)    tar xzf $1   ;;
            *.tar.xz)    tar xJf $1   ;;
            *.bz2)       bunzip2 $1   ;;
            *.rar)       unrar x $1     ;;
            *.gz)        gunzip $1    ;;
            *.tar)       tar xf $1    ;;
            *.tbz2)      tar xjf $1   ;;
            *.tgz)       tar xzf $1   ;;
            *.zip)       unzip $1     ;;
            *.Z)         uncompress $1;;
            *.7z)        7z x $1      ;;
            *)           echo "'$1' cannot be extracted via ex()" ;;
        esac
    else
        echo "'$1' is not a valid file"
    fi
}



copy-font() {
    local font_directories=(
        "$HOME/.local/share/fonts"
        "$HOME/.fonts"
        "/usr/share/fonts"
        "/usr/local/share/fonts"
    )

    # Find all fonts in standard Arch Linux font directories
    local fonts_selected=$(
        find "${font_directories[@]}" -type f \( -name "*.ttf" -o -name "*.ttc" -o -name "*.otf" \) 2>/dev/null \
            | sort -u \
            | fzf --multi --prompt="Select fonts to copy: "
          )

    # If fonts were selected, copy them to the current directory
    if [[ -n "$fonts_selected" ]]; then
        echo "Copying selected fonts to current directory..."
        while IFS= read -r font; do
            cp -v "$font" ./
        done <<< "$fonts_selected"
        echo "Fonts copied successfully!"
    else
        echo "No fonts selected."
    fi
}



ginit() {
    # Check if `gh` and `git` commands are installed
    command -v gh >/dev/null 2>&1 || { echo >&2 "The 'gh' command is required. Please install it before running this function."; return 1; }
    command -v git >/dev/null 2>&1 || { echo >&2 "The 'git' command is required. Please install it before running this function."; return 1; }

    # Check if repository name is provided
    if [ -z "$1" ]; then
        echo "Please provide a repository name as an argument."
        return 1
    fi

    # Options
    local commit_message="first commit"
    local branch_name="main"

    # Check if directory size exceeds 2 GB
    if [ "$(du -sb . | cut -f1)" -gt $((2*1024*1024*1024)) ]; then
        echo "The directory size exceeds 2 GB. Aborting."
        return 1
    fi

    # Create the repository on GitHub
    echo "Creating repository $1 on GitHub..."
    gh repo create "$1" --public

    # Initialize the local Git repository
    echo "Initializing local Git repository..."
    git init

    # Copy the README.md file to the current directory
    # echo "Copying README.md file..."
    # cp ~/Desktop/test/smart-git/BLANK_README.md README.md
    # cp -R ~/Desktop/test/smart-git/images .


    # Add all files in current directory to the staging area
    echo "Adding all files to the staging area..."
    git add .

    # Commit the changes
    echo "Committing changes..."
    git commit -m "$commit_message"

    # Rename the default branch to main
    echo "Renaming default branch to $branch_name..."
    git branch -M "$branch_name"

    # Set the remote origin to the GitHub repository
    echo "Setting remote origin to GitHub repository..."
    git remote add origin "https://github.com/laluxx/$1.git"

    # Push the changes to the remote repository
    echo "Pushing changes to remote repository..."
    git push -u origin "$branch_name"

    echo "Done!"
}

PS1='\[\033[1;34m\]\w\[\033[0m\] \[\033[$([ $? = 0 ] && echo "32" || echo "31")m\]λ\[\033[0m\] '
export LD_LIBRARY_PATH=/home/l/.local/lib/arch-mojo:$LD_LIBRARY_PATH

# Added by LM Studio CLI (lms)
export PATH="$PATH:/home/l/.lmstudio/bin"
# End of LM Studio CLI section

