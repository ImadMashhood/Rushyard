// Rushyard Windows x64 launcher. No compiler or engine is needed by the player.
package main

import (
	"bufio"
	"crypto/sha256"
	_ "embed"
	"fmt"
	"io"
	"net/http"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

// Fedora 44 x64 from Microsoft's WSL distribution catalog.
const imageURL = "https://download.fedoraproject.org/pub/fedora/linux/releases/44/Container/x86_64/images/Fedora-WSL-Base-44-1.7.x86_64.wsl"
const imageHash = "2e5b153ba4b639952bf546be577fc19b832fe8944caa7de342b32f10da7d319a"
const distro = "Rushyard-Game-44"

//go:embed setup.sh
var setup string
var payloadSize, payloadHash string
var input = bufio.NewReader(os.Stdin)
var system = filepath.Join(os.Getenv("SystemRoot"), "System32")
var wsl = filepath.Join(system, "wsl.exe")

func ask(question string) bool {
	fmt.Print(question + " [y/N] ")
	s, _ := input.ReadString('\n')
	return strings.EqualFold(strings.TrimSpace(s), "y")
}

func run(in io.Reader, name string, args ...string) error {
	c := exec.Command(name, args...)
	c.Stdin, c.Stdout, c.Stderr = in, os.Stdout, os.Stderr
	return c.Run()
}

func inside(user string, in io.Reader, args ...string) error {
	return run(in, wsl, append([]string{"--distribution", distro, "--user", user, "--cd", "/", "--exec"}, args...)...)
}

func verify(src io.Reader, dst io.Writer, hash string) error {
	h := sha256.New()
	if _, err := io.Copy(io.MultiWriter(h, dst), src); err != nil {
		return err
	}
	if fmt.Sprintf("%x", h.Sum(nil)) != hash {
		return fmt.Errorf("download failed verification. Please download a fresh copy")
	}
	return nil
}

func fetch(path string) error {
	client := http.Client{Timeout: 30 * time.Minute}
	res, err := client.Get(imageURL)
	if err != nil {
		return err
	}
	defer res.Body.Close()
	if res.StatusCode != 200 {
		return fmt.Errorf("Fedora download returned %s", res.Status)
	}
	f, err := os.Create(path)
	if err != nil {
		return err
	}
	defer f.Close()
	return verify(io.LimitReader(res.Body, 300<<20), f, imageHash)
}

func enableWSL() error {
	if ask("Install or update Microsoft's WSL 2 for Windows? Windows may request administrator approval and a restart.") {
		err := run(os.Stdin, filepath.Join(system, "WindowsPowerShell", "v1.0", "powershell.exe"),
			"-NoProfile", "-Command", "$p = Start-Process -FilePath (Join-Path $env:SystemRoot 'System32\\wsl.exe') -ArgumentList '--install','--no-distribution' -Verb RunAs -Wait -PassThru; exit $p.ExitCode")
		if err != nil {
			return fmt.Errorf("WSL setup returned %v. Check Windows virtualization support and run wsl --update", err)
		}
		fmt.Println("After Windows finishes setup, restart the PC and open Rushyard again.")
	}
	return nil
}

func start() error {
	fmt.Println("RUSHYARD    /    Windows 11 x64    /    WSL 2 preview")
	if exec.Command(wsl, "--version").Run() != nil {
		return enableWSL()
	}
	root, err := os.UserCacheDir()
	if err != nil {
		return err
	}
	root = filepath.Join(root, "RushyardWSL")
	if err = os.MkdirAll(root, 0700); err != nil {
		return err
	}
	vm := filepath.Join(root, "Runtime")
	if _, err = os.Stat(filepath.Join(vm, "ext4.vhdx")); os.IsNotExist(err) {
		if !ask("Set up Rushyard in a separate Fedora 44 WSL instance? This downloads Fedora and graphics packages and uses several GB of disk space.") {
			return nil
		}
		fmt.Println("Downloading and verifying the Fedora runtime...")
		image := filepath.Join(root, "runtime.tar.gz")
		defer os.Remove(image)
		if err = fetch(image); err != nil {
			return err
		}
		fmt.Println("Setting up the game environment...")
		if err = run(os.Stdin, wsl, "--import", distro, vm, image, "--version", "2"); err != nil {
			fmt.Println("Check that virtualization is enabled and that Windows has restarted since WSL installation.")
			return enableWSL()
		}
	}
	if inside("root", nil, "test", "-e", "/etc/rushyard-v1") != nil {
		fmt.Println("Installing graphics and audio packages inside Rushyard. If Fedora asks for a username, enter player.")
		if err = inside("root", os.Stdin, "/bin/bash", "-c", strings.ReplaceAll(setup, "\r", "")); err != nil {
			return fmt.Errorf("runtime setup failed (%v). Check your connection and reopen the launcher", err)
		}
	}
	home := "/home/player/game-" + payloadHash[:16]
	if inside("player", nil, "test", "-e", home+"/.installed") != nil {
		fmt.Println("Verifying game files...")
		exe, err := os.Executable()
		if err != nil {
			return err
		}
		f, err := os.Open(exe)
		if err != nil {
			return err
		}
		defer f.Close()
		size, err := strconv.ParseInt(payloadSize, 10, 64)
		if err != nil || size <= 0 {
			return fmt.Errorf("missing game archive")
		}
		off, err := f.Seek(-size, io.SeekEnd)
		if err != nil {
			return err
		}
		archive := io.NewSectionReader(f, off, size)
		if err = verify(archive, io.Discard, payloadHash); err != nil {
			return err
		}
		fmt.Println("Unpacking Rushyard...")
		if err = inside("player", nil, "mkdir", "-p", home); err != nil {
			return err
		}
		if err = inside("player", io.NewSectionReader(f, off, size), "tar", "-xzf", "-", "-C", home); err != nil {
			return err
		}
		if err = inside("player", nil, "touch", home+"/.installed"); err != nil {
			return err
		}
	}
	fmt.Println("Starting Rushyard. The first launch may take several minutes.")
	if err = inside("player", os.Stdin, "/bin/bash", home+"/play.sh"); err != nil {
		if ask("Graphics startup failed. Try slower software rendering?") {
			return inside("player", os.Stdin, "/bin/bash", home+"/play.sh", "--software")
		}
	}
	return err
}

func main() {
	if err := start(); err != nil {
		fmt.Println("Rushyard could not start.", err)
		fmt.Println("Update WSL and your Windows graphics driver, then try again.")
	} else {
		fmt.Println("Rushyard closed.")
	}
	fmt.Print("Press Enter to close.")
	input.ReadString('\n')
}
