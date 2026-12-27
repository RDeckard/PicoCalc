# PicoCalc wiki

# 📝 Contributing to the PicoCalc Wiki

For the RD8 BIOS and V4 recovery loader, see the [F4 guide for this fork](https://github.com/RDeckard/PicoCalc/blob/master/Code/picocalc_recovery/README.md).
The Arduino upload and SD formatting guides describe ClockworkPi's original setup.

To keep everything organized and consistent, please follow these guidelines when editing or adding wiki pages.

---

## 📌 Contribution Guidelines

1. **Edit or Create Markdown Files**

   - All wiki pages are written in `.md` format.
   - To contribute, modify an existing `.md` file or create a new one under the `wiki/` directory in the repository.

2. **Naming Convention**

   - Use **hyphens (`-`)** to separate words in filenames.
   - **Do not use spaces** in filenames.

     **✅ Correct:** `Getting-Started.md`  
     **❌ Incorrect:** `Getting Started.md`

3. **Submit a Pull Request**

   - After making your changes, create a pull request (PR) to the `PicoCalc` repository.

4. **Automatic Wiki Update**

   - The upstream repository publishes changes under `wiki/` on its master branch to the [ClockworkPi wiki](https://github.com/clockworkpi/PicoCalc/wiki). A change in a fork stays in the fork.

---

## ✅ Example Workflow

Fork [clockworkpi/PicoCalc](https://github.com/clockworkpi/PicoCalc) on GitHub, then replace `YOUR-USERNAME` with your account name.

```bash
git clone https://github.com/YOUR-USERNAME/PicoCalc.git
cd PicoCalc

# Create a new branch
git checkout -b update-getting-started

# Edit or add a markdown file under the wiki/ directory
nano wiki/Getting-Started.md

# Stage and commit your changes
git add wiki/Getting-Started.md
git commit -m "Add Getting Started guide"

# Push your changes and open a Pull Request to original PicoCalc.git
git push origin update-getting-started
```

