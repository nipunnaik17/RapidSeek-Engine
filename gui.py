import tkinter as tk
from tkinter import ttk, messagebox
import subprocess
import threading
import sys
import os

class RapidSeekUI:
    def __init__(self, root):
        self.root = root
        self.root.title("RapidSeek - Local Search Engine")
        self.root.geometry("650x500")
        self.root.configure(padx=20, pady=20)

        title_label = tk.Label(root, text="RapidSeek", font=("Helvetica", 24, "bold"), fg="#0052cc")
        title_label.pack(anchor="w")

        self.status_var = tk.StringVar(value="Starting C++ Engine & Indexing files...")
        status_label = tk.Label(root, textvariable=self.status_var, font=("Helvetica", 10, "italic"), fg="gray")
        status_label.pack(anchor="w", pady=(0, 15))

        search_frame = tk.Frame(root)
        search_frame.pack(fill="x", pady=5)

        self.search_entry = ttk.Entry(search_frame, font=("Helvetica", 14))
        self.search_entry.pack(side="left", fill="x", expand=True, padx=(0, 10))
        self.search_entry.bind("<Return>", lambda event: self.search())

        self.search_btn = ttk.Button(search_frame, text="Search", command=self.search, state="disabled")
        self.search_btn.pack(side="right")

        self.results_text = tk.Text(root, font=("Consolas", 11), wrap="word", bg="#f4f4f4", relief="flat")
        self.results_text.pack(fill="both", expand=True, pady=15)
        
        self.start_engine()

    def start_engine(self):
        import os
        try:
            # Look for the .exe in the exact same folder
            exe_name = "rapidseek.exe" if sys.platform == "win32" else "./rapidseek"
            current_dir = os.path.dirname(os.path.abspath(__file__))
            exe_path = os.path.abspath(os.path.join(current_dir, exe_name))

            self.engine = subprocess.Popen(
                [exe_path],
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1
            )
            threading.Thread(target=self.wait_for_ready, daemon=True).start()
            
        except FileNotFoundError:
            messagebox.showerror("Error", f"Could not find {exe_path}! Did you compile the C++ code?")
            self.root.destroy()

    def wait_for_ready(self):
        # FIXED: Using readline() instead of a loop to prevent buffer freezing
        while True:
            line = self.engine.stdout.readline()
            if not line: 
                break
            if "READY" in line:
                self.root.after(0, self.enable_ui)
                break

    def enable_ui(self):
        self.search_btn.config(state="normal")
        self.status_var.set("Engine Ready. Monitoring for file changes.")
        self.search_entry.focus()

    def search(self):
        query = self.search_entry.get().strip()
        if not query: return
        
        self.results_text.delete(1.0, tk.END)
        self.status_var.set("Searching...")
        
        self.engine.stdin.write(query + "\n")
        self.engine.stdin.flush()
        
        threading.Thread(target=self.read_results, daemon=True).start()

    def read_results(self):
        results = []
        time_taken = "0"
        
        # FIXED: Using readline() to ensure we get results instantly
        while True:
            line = self.engine.stdout.readline()
            if not line: 
                break
            
            line = line.strip()
            if line == "END": 
                break
            
            if line.startswith("TIME:"):
                time_taken = line.split(":")[1]
            else:
                results.append(line)
        
        self.root.after(0, self.display_results, results, time_taken)

    def display_results(self, results, time_taken):
        self.status_var.set("Engine Ready. Monitoring for file changes.")
        self.results_text.insert(tk.END, f"⚡ Found {len(results)} result(s) in {time_taken} microseconds.\n")
        self.results_text.insert(tk.END, "-" * 60 + "\n\n")
        
        if not results:
            self.results_text.insert(tk.END, "No matches found for your query.")
            return

        for i, res in enumerate(results):
            parts = res.split("|")
            if len(parts) == 2:
                path, score = parts[0], parts[1]
                self.results_text.insert(tk.END, f"{i+1}. {path}\n")
                self.results_text.insert(tk.END, f"   ↳ Relevance (TF-IDF): {score}\n\n")

if __name__ == "__main__":
    root = tk.Tk()
    app = RapidSeekUI(root)
    root.mainloop()