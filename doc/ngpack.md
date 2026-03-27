# ggpack file format

```txt
[0-3]                                dictionary offset
[4-7]                                dictionary size
[8-...]                              data
[dict_offset-dict_offset+dict_size]  dictionary 

[0-3] : signature (0x04030201)
[4-7] : string list marker (1)
[8-11] : string list offset (203815)
[12-203814]
{
  "files": [
    {
      "filename": string,
      "offset": int,
      "size": int
    },
  ]
}
[203815] :  offsets marker (7)
[203816-203819] : string offset 1 (num_strings: 19563, size: 78252)
[203820-203823] : string offset 2
...
[282064-282067] : string offset 19563
[282068-282071] : end of string offsets (0xFFFFFFFF)
[282072] : string data marker (8)
[282073-360324] : string data
```
