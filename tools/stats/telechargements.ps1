# Nombre de téléchargements de chaque release GitHub de DiRT 2 Recomp (API publique, sans compte).
# GitHub compte chaque téléchargement d'un fichier joint à une release ; les clones du dépôt et
# les archives « Source code » ne sont pas comptés.
$depot = '41437y/SaLE2'
$releases = Invoke-RestMethod "https://api.github.com/repos/$depot/releases?per_page=100"
$lignes = foreach ($r in $releases) {
    [pscustomobject]@{
        Version         = $r.tag_name
        Date            = if ($r.published_at -is [datetime]) { $r.published_at.ToString('yyyy-MM-dd') } else { ([string]$r.published_at).Substring(0, 10) }
        Telechargements = [int](($r.assets | Measure-Object -Property download_count -Sum).Sum)
        Fichiers        = ($r.assets | ForEach-Object { "$($_.name) ($($_.download_count))" }) -join ', '
    }
}
$lignes | Format-Table -AutoSize -Wrap
"Total : $(($lignes | Measure-Object -Property Telechargements -Sum).Sum) téléchargements"
