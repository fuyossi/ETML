# ETML (Easy Text Markup Language)
[![license](https://img.shields.io/badge/license-MIT-blue)](https://github.com/fuyossi/ETML/blob/main/LICENSE)  
<img src="https://github.com/fuyossi/ETML/raw/refs/heads/main/logo.svg" width="300px">  

**This language and compiler is under development. Specification may be changed before future release. Also, it may contains some bugs, so it may not working correctly as you thought.**  
  
This language is made to write HTML more easily.

## Language Specification
See [https://github.com/fuyossi/ETML/tree/main/example](https://github.com/fuyossi/ETML/tree/main/example) for examples.  
  
\[arg\] stans the argument value.

### Commands for head

| Command | Is required | Converted HTML | Argument | Default | Example |
| :------ | :----: | :------- | :----- | :----- | :------- |
| /lang   | No          | \<html lang="\[arg\]"\> | HTML language. | /lang{en} | /lang{ja} -> \<html lang="ja"\> |
| /title   | No          | \<title\>\[arg\]\</title\> | Title text. | None | /title{example001} -> \<title\>example001\</title\> |
| /description   | No          | \<meta name="description" content="\[arg\]"\> | Description. | None. | /description{example001} -> \<meta name="description" content="example001"\> |
| /viewport   | No          | **If \[arg\] = {}:**<br>\<meta name="viewport" content="width=device-width,initial-scale=1"\><br>**Else:**<br>\<meta name="viewport" content="\[arg\]"> | Viewport. | None. | /lang{} -> \<meta name="viewport" content="width=device-width,initial-scale=1"\> |

### Commands for body

| Command | Is required | Converted HTML | Argument | Default | Example |
| :------ | :----: | :------- | :----- | :----- | :------- |
| /body   | Yes          | \<body\> | None. | None. | /body -> \<body\> |
| \body   | Yes          | \</body\> | None. | None. | \body -> \</body\> |
| /\[Any characters\]   | No          | \<\[Any characters\]\> | None. | None. | /main -> \<main\><br>/p -> \<p\> |
| \\\[Any characters\]   | No          | \</\[Any characters\]\> | None. | None. | \main -> \</main\><br>\p -> \</p\> |

Normal text except command will be outputted exactly.  
**Example:**
```plaintext
/lang{ja}
/title{example001}
text1

/body
    text2
\body
```
```html
<!DOCTYPE html>
<html lang="ja">

<head>
    <meta charset="utf-8">
    <title>example001</title>
text1
</head>

<body>
text2
</body>

</html>

```

## How to build the compiler
Windows user:
```powershell
gcc -o "path\to\output\etml.exe" "path\to\source\etml.c"
```
Mac or Linux user:
```bash
gcc -o /path/to/output/etml /path/to/source/etml.c
```
And just put to the folder wherever you want, like `C:\etml` or `/usr/local/bin`.  
  
Or you can download the pre-builded binary from the release page.

## Compiler usage
```plaintext
Usage: etml[.exe] [options]
  -f, --file     Specify the input ETML file path
  -o, --output   Specify the output HTML file path
  -V, --version  Show version info
  -h, --help     Show this help
  -d, --debug    Enable debug mode
```

## About Licensing
Copyright (c) 2027 fuyossi  
Released under the MIT license  
[https://opensource.org/licenses/mit-license.php](https://opensource.org/licenses/mit-license.php)
